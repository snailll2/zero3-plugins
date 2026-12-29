/* Public alert Resource + transition events. Included in worker.c (owner thread). */
static const char *alarm_periods[]={"5h","day","week","month"};
static void alarm_init(z3_resource *r,const plan_source *s){
 memset(r,0,sizeof *r);snprintf(r->id,sizeof r->id,PLAN_ID ".%s.alerts",s->id);strcpy(r->type,"ai_plan_alert");snprintf(r->name,sizeof r->name,"%.65s alerts",s->name);r->quality=Z3_VALID;
 for(int k=0;k<11;k++){z3_field *f=&r->fields[r->field_count++];if(k<4)snprintf(f->key,sizeof f->key,"severity_%s",alarm_periods[k]);else if(k<8)snprintf(f->key,sizeof f->key,"forecast_%s",alarm_periods[k-4]);else strcpy(f->key,k==8?"health":k==9?"failures":"checked_at");f->value.kind=Z3_V_INT;f->value.as.i=-1;}
}
static int alarm_health_read(const worker *w,int i,int64_t now,int64_t *checked,int64_t *failures,int64_t *observed,int64_t forecasts[4],int64_t resets[4]){
 const plan_source *s=&w->cfg.sources[i];char path[384],name[100],buf[2049];struct stat st;
 snprintf(path,sizeof path,"%s/.collector-state",w->cfg.dir);snprintf(name,sizeof name,"health.%s.%s.json",s->vendor,s->id);
 int dir=open(path,O_RDONLY|O_DIRECTORY|O_NOFOLLOW);if(dir<0)return -1;
 if(fstat(dir,&st)||st.st_uid!=geteuid()||(st.st_mode&077)){close(dir);return -1;}
 int fd=openat(dir,name,O_RDONLY|O_NONBLOCK|O_NOFOLLOW);close(dir);if(fd<0)return -1;
 if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_uid!=geteuid()||(st.st_mode&077)||st.st_nlink!=1||st.st_size<=0||st.st_size>2048){close(fd);return -1;}
 ssize_t n=read(fd,buf,sizeof buf);close(fd);if(n!=st.st_size)return -1;
 yyjson_doc *d=yyjson_read(buf,(size_t)n,0);if(!d)return -1;yyjson_val *o=yyjson_doc_get_root(d);int result=-1;
 const char *id=exact_string(yyjson_obj_get(o,"source_id")),*vendor=exact_string(yyjson_obj_get(o,"vendor"));
 yyjson_val *at=yyjson_obj_get(o,"checked_at"),*ob=yyjson_obj_get(o,"observed_at"),*f=yyjson_obj_get(o,"failures"),*h=yyjson_obj_get(o,"health"),*pred=yyjson_obj_get(o,"forecasts");
 if(!unique_json(o)||!id||strcmp(id,s->id)||!vendor||strcmp(vendor,s->vendor)||!yyjson_is_uint(at)||!yyjson_is_uint(f)||!yyjson_is_uint(h)||yyjson_get_uint(h)>2||yyjson_get_uint(f)>INT32_MAX||yyjson_get_uint(at)>INT64_MAX||!unique_json(pred))goto done;
 int64_t t=(int64_t)yyjson_get_uint(at);if(t<=0||t>now+60)goto done;
 *checked=t;*failures=(int64_t)yyjson_get_uint(f);if(now-t>(!strcmp(s->vendor,"claude_console")?3600:900)){result=3;goto done;}
 result=(int)yyjson_get_uint(h);if(result!=0)goto done;
 if(!yyjson_is_uint(ob)||yyjson_get_uint(ob)>INT64_MAX)goto done;
 *observed=(int64_t)yyjson_get_uint(ob);
 for(int k=0;k<4;k++){yyjson_val *v=yyjson_obj_get(pred,alarm_periods[k]);if(!unique_json(v))continue;yyjson_val *e=yyjson_obj_get(v,"exhaustion_at"),*rr=yyjson_obj_get(v,"reset_at");if(!yyjson_is_uint(e)||!yyjson_is_uint(rr)||yyjson_get_uint(e)>INT64_MAX||yyjson_get_uint(rr)>INT64_MAX)continue;forecasts[k]=(int64_t)yyjson_get_uint(e);resets[k]=(int64_t)yyjson_get_uint(rr);}
 done:yyjson_doc_free(d);return result;
}
/* 5 percentage points hysteresis; unknown data does not generate recovery events. */
static int alarm_severity(double v,int previous,unsigned warning,unsigned critical){
 if(v<=0)return 0;
 if(v>=critical)return 2;
 if(previous==2&&v>=(double)critical-5)return 2;
 if(v>=warning)return 1;
 if(previous>=1&&v>0&&v>=(double)warning-5)return 1;
 return 0;
}
static void alarm_emit(worker *w,const z3_resource *r,const char *key,int value,int *latch){
 if(value<0)return;
 /* Stored latch is value+1 (zero initialized = unknown). Initial normal is silent. */
 if(*latch==value+1)return;
 if(!*latch&&!value){*latch=1;return;}
 if(!w->host.event_publish){*latch=value+1;return;}
 char topic[64];snprintf(topic,sizeof topic,"ai_plan.%s",key);z3_value p={.kind=Z3_V_INT,.as.i=value};
 if(!w->host.event_publish(w->host.context,w->host.identity,r->id,topic,&p))*latch=value+1;
}
static void alarm_update(worker *w,int i,const z3_resource *quota,int64_t now){
 if(!w->cfg.policies[i].enabled)return;
 z3_resource r;alarm_init(&r,&w->cfg.sources[i]);int64_t checked=-1,failures=-1,observed=-1,est[4]={0},resets[4]={0};
 int health=alarm_health_read(w,i,now,&checked,&failures,&observed,est,resets);
 if(health<0&&now>=w->started&&now-w->started>=900)health=3;
 r.fields[8].value.as.i=health;r.fields[9].value.as.i=failures;r.fields[10].value.as.i=checked;
 const z3_value *obs=z3_resource_field(quota,"observed_at");
 for(int k=0;k<4;k++){
  const z3_value *v=&quota->fields[2+k*2].value,*reset=&quota->fields[3+k*2].value;
  if(quota->quality!=Z3_VALID||v->kind!=Z3_V_REAL)continue;
  r.fields[k].value.as.i=alarm_severity(v->as.real,w->quota_latch[i][k]-1,w->cfg.policies[i].warning,w->cfg.policies[i].critical);
  if(health==0&&obs&&obs->kind==Z3_V_INT&&obs->as.i==observed&&reset->kind==Z3_V_INT&&reset->as.i==resets[k]&&resets[k]>now&&est[k]>=observed&&est[k]>=now){
   r.fields[4+k].value.as.i=est[k]<resets[k]&&est[k]-now<=(int64_t)w->cfg.policies[i].forecast_minutes*60?1:0;
  }
 }
 if(memcmp(&r,&w->alarms[i],sizeof r)){if(w->host.publish(w->host.context,w->host.identity,&r))return;w->alarms[i]=r;}
 for(int k=0;k<4;k++){alarm_emit(w,&r,r.fields[k].key,(int)r.fields[k].value.as.i,&w->quota_latch[i][k]);alarm_emit(w,&r,r.fields[k+4].key,(int)r.fields[k+4].value.as.i,&w->forecast_latch[i][k]);}
 alarm_emit(w,&r,"health",health,&w->health_latch[i]);
}
