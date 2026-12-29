#define _POSIX_C_SOURCE 200809L
#include "plan.h"
#include <z3/plugin.h>
#include <z3/web_plugin.h>
#include <yyjson.h>
#include "online_page.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <dirent.h>
#include <errno.h>
static const char schema[]="[2,2,[\"AI Plan 数据源\",\"AI Plan sources\",\"AI Plan 資料源\"],[[\"web_menu\",\"general\",[\"Web 菜单\",\"Web menu\",\"Web 選單\"],0,0,0,0],[\"custom_web\",\"general\",[\"自定义页面\",\"Custom page\",\"自訂頁面\"],0,0,0,0],[\"enabled\",\"general\",[\"启用\",\"Enabled\",\"啟用\"],0,0,0,0],[\"sources\",\"general\",[\"数据源 ID|厂商|名称\",\"ID|vendor|name\",\"資料源 ID|廠商|名稱\"],3,1,8,159],[\"snapshot_dir\",\"general\",[\"快照目录\",\"Snapshot directory\",\"快照目錄\"],2,1,255,0],[\"interval\",\"general\",[\"读取周期(秒)\",\"Poll seconds\",\"讀取週期(秒)\"],1,5,300,0],[\"stale_seconds\",\"general\",[\"过期时间(秒)\",\"Stale seconds\",\"過期時間(秒)\"],1,60,86400,0],[\"alerts_enabled\",\"general\",[\"启用额度告警\",\"Enable alerts\",\"啟用額度告警\"],0,0,0,0],[\"alert_warning\",\"general\",[\"预警百分比\",\"Warning percent\",\"預警百分比\"],1,1,99,0],[\"alert_critical\",\"general\",[\"严重百分比\",\"Critical percent\",\"嚴重百分比\"],1,2,100,0],[\"alert_forecast_minutes\",\"general\",[\"预计耗尽提前分钟\",\"Forecast lead minutes\",\"預計耗盡提前分鐘\"],1,1,1440,0],[\"alert_policies\",\"general\",[\"数据源告警覆盖\",\"Source alert overrides\",\"資料源告警覆寫\"],3,0,8,127]],{\"web_menu\":true,\"custom_web\":true,\"enabled\":false,\"sources\":[\"codex-home|codex|Codex Home\"],\"snapshot_dir\":\"/data/zero3/ai-plan\",\"interval\":15,\"stale_seconds\":86400,\"alerts_enabled\":false,\"alert_warning\":80,\"alert_critical\":95,\"alert_forecast_minutes\":60,\"alert_policies\":[]},[1,1,[\"AI Plan 数据源\",\"AI Plan sources\",\"AI Plan 資料源\"],[[\"web_menu\",\"general\",[\"Web 菜单\",\"Web menu\",\"Web 選單\"],0,0,0,0],[\"custom_web\",\"general\",[\"自定义页面\",\"Custom page\",\"自訂頁面\"],0,0,0,0],[\"enabled\",\"general\",[\"启用\",\"Enabled\",\"啟用\"],0,0,0,0],[\"sources\",\"general\",[\"数据源 ID|厂商|名称\",\"ID|vendor|name\",\"資料源 ID|廠商|名稱\"],3,1,8,159],[\"snapshot_dir\",\"general\",[\"快照目录\",\"Snapshot directory\",\"快照目錄\"],2,1,255,0],[\"interval\",\"general\",[\"读取周期(秒)\",\"Poll seconds\",\"讀取週期(秒)\"],1,5,300,0],[\"stale_seconds\",\"general\",[\"过期时间(秒)\",\"Stale seconds\",\"過期時間(秒)\"],1,60,86400,0],[\"alerts_enabled\",\"general\",[\"启用额度告警\",\"Enable alerts\",\"啟用額度告警\"],0,0,0,0],[\"alert_warning\",\"general\",[\"预警百分比\",\"Warning percent\",\"預警百分比\"],1,1,99,0],[\"alert_critical\",\"general\",[\"严重百分比\",\"Critical percent\",\"嚴重百分比\"],1,2,100,0],[\"alert_forecast_minutes\",\"general\",[\"预计耗尽提前分钟\",\"Forecast lead minutes\",\"預計耗盡提前分鐘\"],1,1,1440,0]],{\"web_menu\":true,\"custom_web\":true,\"enabled\":false,\"sources\":[\"codex-home|codex|Codex Home\"],\"snapshot_dir\":\"/data/zero3/ai-plan\",\"interval\":15,\"stale_seconds\":86400,\"alerts_enabled\":false,\"alert_warning\":80,\"alert_critical\":95,\"alert_forecast_minutes\":60}]]";
typedef struct {plan_config cfg;z3_host host;z3_resource last[PLAN_MAX];int next;int64_t due;z3_stateful_local_service *service; bool menu,custom; int result[PLAN_MAX]; unsigned pending; z3_resource alarms[PLAN_MAX]; int quota_latch[PLAN_MAX][4], forecast_latch[PLAN_MAX][4], health_latch[PLAN_MAX]; int64_t started; z3_resource histories[PLAN_MAX],overview,overview_select; struct stat history_stat[PLAN_MAX]; bool history_cached[PLAN_MAX];} worker;

static int reply(int status,const char *body,void **out,size_t *n);
static int unique_json(yyjson_val *o){if(!yyjson_is_obj(o))return 0;size_t i,m;yyjson_val *k,*v;yyjson_obj_foreach(o,i,m,k,v){const char *a=yyjson_get_str(k);if(!a||strlen(a)!=yyjson_get_len(k))return 0;size_t j,l;yyjson_val *k2,*v2;yyjson_obj_foreach(o,j,l,k2,v2){if(j>=i)break;const char *b=yyjson_get_str(k2);if(a&&b&&!strcmp(a,b))return 0;}}return 1;}
static int source_is_claude_console(const plan_source *s){return !strcmp(s->vendor,"claude_console");}
static int source_is_minimax(const plan_source *s){return !strcmp(s->vendor,"minimax")||!strcmp(s->vendor,"minimax_cn")||!strcmp(s->vendor,"minimax_global");}
static int source_has_key(const plan_source *s){return source_is_claude_console(s)||!strcmp(s->vendor,"glm")||!strcmp(s->vendor,"zai")||source_is_minimax(s);}
/* Keep the legacy Claude filename; new filenames are vendor-bound. IDs cannot contain dots. */
static int key_name(const plan_source *s,char *out,size_t cap){
 if(!source_has_key(s))return -1;
 int k=source_is_claude_console(s)?snprintf(out,cap,"%s.key",s->id):snprintf(out,cap,"%s.%s.key",s->vendor,s->id);
 return k<0||(size_t)k>=cap?-1:0;
}
static int key_path(const plan_source *s,const char *dir,char *out,size_t cap){char name[100];if(key_name(s,name,sizeof name))return -1;int k=snprintf(out,cap,"%s/%s",dir,name);return k<0||(size_t)k>=cap?-1:0;}
static int private_dir(const char *path){
 struct stat st;
 if(mkdir(path,0700)&&errno!=EEXIST)return -1;
 if(lstat(path,&st)||!S_ISDIR(st.st_mode)||S_ISLNK(st.st_mode)||st.st_uid!=geteuid()||(st.st_mode&077))return -1;
 return 0;
}
static int write_all(int fd,const char *p,size_t n){while(n){ssize_t k=write(fd,p,n);if(k<0){if(errno==EINTR)continue;return -1;}p+=k;n-=(size_t)k;}return 0;}
static int atomic_private_file(const char *path,const char *data,size_t len){
 char tmp[512];if(snprintf(tmp,sizeof tmp,"%s.tmp.%ld",path,(long)getpid())>=(int)sizeof tmp)return -1;
 int fd=open(tmp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600);if(fd<0)return -1;
 int rc=write_all(fd,data,len)||fsync(fd)||fchmod(fd,0600);int saved=errno;if(close(fd)&&!rc){rc=-1;saved=errno;}
 if(!rc&&rename(tmp,path)){rc=-1;saved=errno;}if(rc)unlink(tmp);errno=saved;return rc?-1:0;
}
static int json_escape(const char *src,char *dst,size_t cap){size_t n=0;for(const unsigned char *p=(const unsigned char*)src;*p;p++){const char *rep=NULL;char one[2]={0};if(*p=='"')rep="\\\"";else if(*p=='\\')rep="\\\\";else if(*p=='\n')rep="\\n";else if(*p=='\r')rep="\\r";else if(*p=='\t')rep="\\t";else if(*p<0x20)return -1;else{one[0]=(char)*p;rep=one;}size_t k=strlen(rep);if(n+k+1>=cap)return -1;memcpy(dst+n,rep,k);n+=k;}dst[n]=0;return (int)n;}
static void cleanup_provider_keys(const plan_config *cfg,const char *dir){
 struct stat ds;if(lstat(dir,&ds)||!S_ISDIR(ds.st_mode)||ds.st_uid!=geteuid()||(ds.st_mode&077))return;
 DIR *dp=opendir(dir);if(!dp)return;struct dirent *de;
 while((de=readdir(dp))){size_t n=strlen(de->d_name);if(n<5||strcmp(de->d_name+n-4,".key"))continue;
  int keep=0;for(int i=0;i<cfg->count;i++){char name[100];if(!key_name(&cfg->sources[i],name,sizeof name)&&!strcmp(name,de->d_name))keep=1;}
  if(!keep)unlinkat(dirfd(dp),de->d_name,0);
 }closedir(dp);
}
static int write_collector_config(const plan_config *cfg){
 char path[384],secrets[384],imports[384];
 if(snprintf(path,sizeof path,"%s/.collector.json",cfg->dir)>=(int)sizeof path||
    snprintf(secrets,sizeof secrets,"%s/.secrets",cfg->dir)>=(int)sizeof secrets||
    snprintf(imports,sizeof imports,"%s/imports",cfg->dir)>=(int)sizeof imports)return -1;
 if(!cfg->count){unlink(path);cleanup_provider_keys(cfg,secrets);return 0;}
 if(mkdir(cfg->dir,0700)&&errno!=EEXIST)return -1;
 struct stat ds;if(lstat(cfg->dir,&ds)||!S_ISDIR(ds.st_mode)||S_ISLNK(ds.st_mode)||ds.st_uid!=geteuid()||(ds.st_mode&022)||access(cfg->dir,W_OK|X_OK))return -1;
 int need_secrets=0,need_imports=0;
 for(int i=0;i<cfg->count;i++){
  if(source_has_key(&cfg->sources[i]))need_secrets=1;
  if(strcmp(cfg->sources[i].vendor,"glm")&&strcmp(cfg->sources[i].vendor,"zai"))need_imports=1;
 }
 if(need_secrets&&private_dir(secrets))return -1;
 if(need_imports&&private_dir(imports))return -1;
 char dirq[600];if(json_escape(cfg->dir,dirq,sizeof dirq)<0)return -1;
 char out[8192];size_t n=0;int k=snprintf(out,sizeof out,"{\"sources\":[");if(k<0||(size_t)k>=sizeof out)return -1;n=(size_t)k;
 for(int i=0;i<cfg->count;i++){
  const plan_source *s=&cfg->sources[i];
  const char *format="normalized";char idq[100],vendorq[100],pathq[600],input[512],keypath[512],region[16]="";
  if(json_escape(s->id,idq,sizeof idq)<0||json_escape(s->vendor,vendorq,sizeof vendorq)<0)return -1;
  input[0]=keypath[0]=0;
  if(!strcmp(s->vendor,"codex"))format="codex";
  else if(!strcmp(s->vendor,"glm")){format="glm";strcpy(region,"cn");}
  else if(!strcmp(s->vendor,"zai")){format="glm";strcpy(region,"global");}
  else if(source_is_minimax(s)){format="minimax";strcpy(region,!strcmp(s->vendor,"minimax_global")?"global":"cn");}
  else if(source_is_claude_console(s))format="claude_console";
  else if(!strcmp(s->vendor,"claude"))format="claude";
  else if(!strcmp(s->vendor,"kimi"))format="kimi";
  else format="normalized";
  if(source_has_key(s)&& (key_path(s,secrets,keypath,sizeof keypath)||json_escape(keypath,pathq,sizeof pathq)<0))return -1;
  if(source_is_claude_console(s)){
   k=snprintf(out+n,sizeof out-n,"%s{\"id\":\"%s\",\"vendor\":\"%s\",\"format\":\"%s\",\"credential_file\":\"%s\",\"interval\":900}",i?",":"",idq,vendorq,format,pathq);
  }else if(!strcmp(format,"claude")||!strcmp(format,"kimi")||!strcmp(format,"normalized")){
   if(snprintf(input,sizeof input,"%s/%s.json",imports,s->id)>=(int)sizeof input||json_escape(input,pathq,sizeof pathq)<0)return -1;
   k=snprintf(out+n,sizeof out-n,"%s{\"id\":\"%s\",\"vendor\":\"%s\",\"format\":\"%s\",\"input\":\"%s\",\"interval\":180}",i?",":"",idq,vendorq,format,pathq);
  }else if(!strcmp(format,"glm")){
   k=snprintf(out+n,sizeof out-n,"%s{\"id\":\"%s\",\"vendor\":\"%s\",\"format\":\"glm\",\"region\":\"%s\",\"key_env\":\"GLM_CODING_API_KEY\",\"credential_file\":\"%s\",\"interval\":180}",i?",":"",idq,vendorq,region,pathq);
  }else if(!strcmp(format,"minimax")&&!strcmp(s->vendor,"minimax")){
   if(snprintf(input,sizeof input,"%s/%s.json",imports,s->id)>=(int)sizeof input||json_escape(input,pathq,sizeof pathq)<0)return -1;
   k=snprintf(out+n,sizeof out-n,"%s{\"id\":\"%s\",\"vendor\":\"%s\",\"format\":\"minimax\",\"input\":\"%s\",\"interval\":180}",i?",":"",idq,vendorq,pathq);
  }else if(!strcmp(format,"minimax")){
   k=snprintf(out+n,sizeof out-n,"%s{\"id\":\"%s\",\"vendor\":\"%s\",\"format\":\"minimax\",\"region\":\"%s\",\"credential_file\":\"%s\",\"interval\":180}",i?",":"",idq,vendorq,region,pathq);
  }else{
   k=snprintf(out+n,sizeof out-n,"%s{\"id\":\"%s\",\"vendor\":\"%s\",\"format\":\"codex\",\"interval\":180}",i?",":"",idq,vendorq);
  }
  if(k<0||(size_t)k>=sizeof out-n)return -1;
  n+=(size_t)k;
 }
 k=snprintf(out+n,sizeof out-n,"],\"destination\":{\"kind\":\"local\",\"directory\":\"%s\"}}",dirq);
 if(k<0||(size_t)k>=sizeof out-n)return -1;
 n+=(size_t)k;
 int rc=atomic_private_file(path,out,n);if(!rc)cleanup_provider_keys(cfg,secrets);return rc;
}
/* A89 does not authenticate remote administrators by itself. Explicit deployment opt-in
 * is required in addition to HTTPS; the trusted admin boundary must be enforced externally. */
static int credential_write_allowed(void){const char *tls=getenv("Z3_WEB_TLS_ENABLED"),*admin=getenv("Z3_AI_PLAN_CREDENTIAL_ADMIN");return tls&&!strcmp(tls,"1")&&admin&&!strcmp(admin,"1");}
static const char *exact_string(yyjson_val *v){const char *s=yyjson_get_str(v);return s&&strlen(s)==yyjson_get_len(v)?s:NULL;}
static const plan_source *credential_source(worker *w,yyjson_val *root){
 if(!unique_json(root))return NULL;
 const char *id=exact_string(yyjson_obj_get(root,"source_id")),*vendor=exact_string(yyjson_obj_get(root,"vendor"));
 if(!id)return NULL;
 for(int i=0;i<w->cfg.count;i++){const plan_source *s=&w->cfg.sources[i];if(!strcmp(id,s->id)&&source_has_key(s)&&((vendor&&!strcmp(vendor,s->vendor))||(!yyjson_obj_get(root,"vendor")&&source_is_claude_console(s))))return s;}
 return NULL;
}
static int valid_provider_key(const plan_source *s,const char *key,size_t len){
 if(!key||len<8||len>512)return 0;
 if(source_is_claude_console(s))return len>=20&&!strncmp(key,"sk-ant-",7)&&strspn(key,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")==len;
 for(size_t i=0;i<len;i++){unsigned char c=(unsigned char)key[i];if(c<33||c>126)return 0;}return 1;
}
static int credential_operation(worker *w,unsigned op,const void *body,size_t len,void **out,size_t *n){
 if(op!=4&&!credential_write_allowed())return reply(403,"{\"ok\":false,\"error\":\"https_and_admin_required\"}",out,n);
 if(!body||!len||len>2048)return reply(400,"{\"ok\":false,\"error\":\"invalid_request\"}",out,n);
 yyjson_doc *d=yyjson_read(body,len,0);if(!d)return reply(400,"{\"ok\":false,\"error\":\"invalid_json\"}",out,n);
 yyjson_val *root=yyjson_doc_get_root(d);const plan_source *s=credential_source(w,root);
 if(!s){yyjson_doc_free(d);return reply(404,"{\"ok\":false,\"error\":\"unknown_source_or_vendor\"}",out,n);}
 char dir[384],path[512];if(snprintf(dir,sizeof dir,"%s/.secrets",w->cfg.dir)>=(int)sizeof dir||private_dir(dir)||key_path(s,dir,path,sizeof path)){yyjson_doc_free(d);return reply(503,"{\"ok\":false,\"error\":\"secret_store_unavailable\"}",out,n);}
 if(op==4){struct stat st;int rc=lstat(path,&st),err=errno;yyjson_doc_free(d);
  if(rc&&err!=ENOENT)return reply(503,"{\"ok\":false,\"error\":\"secret_store_unavailable\"}",out,n);
  if(!rc&&(!S_ISREG(st.st_mode)||st.st_uid!=geteuid()||st.st_nlink!=1||(st.st_mode&0777)!=0600||st.st_size<8||st.st_size>512))return reply(200,"{\"ok\":true,\"configured\":false,\"mode\":\"invalid_file\"}",out,n);
  if(!rc)return reply(200,"{\"ok\":true,\"configured\":true,\"mode\":\"local_key\"}",out,n);
  return reply(200,(source_is_claude_console(s)||source_is_minimax(s))?"{\"ok\":true,\"configured\":false,\"mode\":\"not_configured\"}":"{\"ok\":true,\"configured\":false,\"mode\":\"legacy_fallback_possible\"}",out,n);
 }
 if(op==11){yyjson_doc_free(d);int rc=unlink(path);if(rc&&errno!=ENOENT)return reply(503,"{\"ok\":false,\"error\":\"secret_delete_failed\"}",out,n);return reply(200,"{\"ok\":true,\"deleted\":true}",out,n);}
 const char *key=exact_string(yyjson_obj_get(root,"api_key"));size_t keylen=key?strlen(key):0;
 if(!valid_provider_key(s,key,keylen)){yyjson_doc_free(d);return reply(400,"{\"ok\":false,\"error\":\"invalid_key\"}",out,n);}
 int rc=atomic_private_file(path,key,keylen);yyjson_doc_free(d);
 return rc?reply(503,"{\"ok\":false,\"error\":\"secret_write_failed\"}",out,n):reply(200,"{\"ok\":true,\"stored\":true}",out,n);
}
static int collector_call(worker *w,const char *request,void **out,size_t *n){
 char path[sizeof(((struct sockaddr_un*)0)->sun_path)];if(snprintf(path,sizeof path,"%s/.collector.sock",w->cfg.dir)>=(int)sizeof path)return reply(503,"{\"ok\":false,\"error\":\"collector_socket_path_invalid\"}",out,n);
 int fd=socket(AF_UNIX,SOCK_STREAM,0);if(fd<0)return reply(503,"{\"ok\":false,\"error\":\"collector_offline\"}",out,n);struct timeval tv={.tv_sec=5,.tv_usec=0};setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof tv);setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof tv);struct sockaddr_un a={.sun_family=AF_UNIX};strcpy(a.sun_path,path);if(connect(fd,(struct sockaddr*)&a,sizeof a)){close(fd);return reply(503,"{\"ok\":false,\"error\":\"collector_offline\"}",out,n);}
 size_t len=strlen(request);if(write_all(fd,request,len)||write_all(fd,"\n",1)){close(fd);return reply(503,"{\"ok\":false,\"error\":\"collector_request_failed\"}",out,n);}char buf[8193];size_t used=0;while(used<sizeof buf-1){ssize_t got=read(fd,buf+used,sizeof buf-1-used);if(got<0){if(errno==EINTR)continue;close(fd);return reply(503,"{\"ok\":false,\"error\":\"collector_read_failed\"}",out,n);}if(!got)break;used+=(size_t)got;if(memchr(buf,'\n',used))break;}close(fd);if(!used||used>=sizeof buf-1)return reply(503,"{\"ok\":false,\"error\":\"collector_bad_reply\"}",out,n);buf[used]=0;char *nl=strchr(buf,'\n');if(nl)*nl=0;return reply(200,buf,out,n);
}
static int configure(void *ctx,const char *j,size_t n){worker *w=ctx;int rc=plan_config_parse(&w->cfg,j,n);if(rc)return rc;yyjson_doc *d=yyjson_read(j,n,0);if(!d)return Z3_INVALID;yyjson_val *r=yyjson_doc_get_root(d),*m=yyjson_obj_get(r,"web_menu"),*c=yyjson_obj_get(r,"custom_web");if((m&&!yyjson_is_bool(m))||(c&&!yyjson_is_bool(c))){yyjson_doc_free(d);return Z3_INVALID;}w->menu=!m||yyjson_is_true(m);w->custom=!c||yyjson_is_true(c);yyjson_doc_free(d);return write_collector_config(&w->cfg)?Z3_FAILED:Z3_OK;}
static int reply(int status,const char *body,void **out,size_t *n){*n=strlen(body);*out=malloc(*n+1);if(!*out){*n=0;return 503;}memcpy(*out,body,*n+1);return status;}
static int handle(void *ctx,unsigned op,const char *meta,const void *body,size_t len,void **out,size_t *n){
 worker *w=ctx;*out=NULL;*n=0;if(*meta)return reply(400,"{\"ok\":false}",out,n);
 if(op==Z3_WEB_DESCRIPTOR){char b[1600];snprintf(b,sizeof b,"{\"version\":1,\"menu\":%s,\"mode\":\"%s\",\"title\":\"AI Plan Monitor\",\"routes\":[{\"name\":\"status\",\"op\":1,\"binary\":false},{\"name\":\"refresh\",\"op\":2,\"binary\":false},{\"name\":\"credential\",\"op\":3,\"binary\":false},{\"name\":\"credential-status\",\"op\":4,\"binary\":false},{\"name\":\"collector-check\",\"op\":5,\"binary\":false},{\"name\":\"collector-refresh\",\"op\":6,\"binary\":false},{\"name\":\"collector-status\",\"op\":7,\"binary\":false},{\"name\":\"collector-reload\",\"op\":8,\"binary\":false},{\"name\":\"collector-job\",\"op\":9,\"binary\":false},{\"name\":\"collector-history\",\"op\":10,\"binary\":false},{\"name\":\"credential-delete\",\"op\":11,\"binary\":false}]}",w->menu?"true":"false",w->custom?"custom":"standard");return reply(200,b,out,n);}
 if(op==Z3_WEB_PAGE&&w->custom)return reply(200,online_page,out,n);
 if(op==3||op==4||op==11)return credential_operation(w,op,body,len,out,n);
 if(op>=5&&op<=10){char req[512];int k=0;
  if(op==7||op==8){if(len>2)return reply(400,"{\"ok\":false}",out,n);k=snprintf(req,sizeof req,"{\"op\":\"%s\"}",op==7?"status":"reload");}
  else if(op==9){if(!body||!len||len>128)return reply(400,"{\"ok\":false}",out,n);yyjson_doc *d=yyjson_read(body,len,0);if(!d)return reply(400,"{\"ok\":false}",out,n);const char *v=yyjson_get_str(yyjson_obj_get(yyjson_doc_get_root(d),"job_id"));char id[17]={0};if(v&&strlen(v)==16&&strspn(v,"0123456789abcdef")==16)strcpy(id,v);yyjson_doc_free(d);if(!*id)return reply(400,"{\"ok\":false,\"error\":\"invalid_job_id\"}",out,n);k=snprintf(req,sizeof req,"{\"op\":\"job\",\"job_id\":\"%s\"}",id);}
  else{if(!body||!len||len>256)return reply(400,"{\"ok\":false}",out,n);yyjson_doc *d=yyjson_read(body,len,0);if(!d)return reply(400,"{\"ok\":false}",out,n);yyjson_val *root=yyjson_doc_get_root(d);const char *idv=yyjson_get_str(yyjson_obj_get(root,"source_id"));char id[49]={0};if(idv&&strlen(idv)<sizeof id)strcpy(id,idv);int allowed=0;for(int i=0;*id&&i<w->cfg.count;i++)if(!strcmp(id,w->cfg.sources[i].id))allowed=1;
   if(op==10){const char *period=yyjson_get_str(yyjson_obj_get(root,"period"));char per[8]={0};int valid_period=period&&strlen(period)<sizeof per&&(!strcmp(period,"5h")||!strcmp(period,"day")||!strcmp(period,"week")||!strcmp(period,"month"));if(valid_period)strcpy(per,period);else allowed=0;yyjson_doc_free(d);if(!allowed)return reply(404,"{\"ok\":false,\"error\":\"unknown_source_or_period\"}",out,n);k=snprintf(req,sizeof req,"{\"op\":\"history\",\"source\":\"%s\",\"period\":\"%s\"}",id,per);}
   else{yyjson_doc_free(d);if(!allowed)return reply(404,"{\"ok\":false,\"error\":\"unknown_source\"}",out,n);k=snprintf(req,sizeof req,"{\"op\":\"%s\",\"source\":\"%s\"}",op==5?"check":"refresh",id);}
  }
  if(k<0||(size_t)k>=sizeof req)return reply(400,"{\"ok\":false}",out,n);
  return collector_call(w,req,out,n);
 }
 if(op==2){w->pending=(1u<<w->cfg.count)-1u;return reply(202,"{\"ok\":true,\"queued\":true,\"scope\":\"local_snapshot\"}",out,n);}
 if(op!=1)return reply(404,"{\"ok\":false}",out,n);
 if(len)return reply(400,"{\"ok\":false}",out,n);
 yyjson_mut_doc *d=yyjson_mut_doc_new(NULL);if(!d)return 503;yyjson_mut_val *root=yyjson_mut_obj(d),*arr=yyjson_mut_arr(d);if(!root||!arr)goto fail;yyjson_mut_doc_set_root(d,root);
 #define ADD(x) do{if(!(x))goto fail;}while(0)
 ADD(yyjson_mut_obj_add_bool(d,root,"ok",true));ADD(yyjson_mut_obj_add_uint(d,root,"pending",w->pending));ADD(yyjson_mut_obj_add_val(d,root,"sources",arr));
 for(int i=0;i<w->cfg.count;i++){const z3_resource *r=&w->last[i];yyjson_mut_val *o=yyjson_mut_obj(d),*fields=yyjson_mut_obj(d);ADD(o&&fields);ADD(yyjson_mut_arr_append(arr,o));ADD(yyjson_mut_obj_add_strcpy(d,o,"id",w->cfg.sources[i].id));ADD(yyjson_mut_obj_add_strcpy(d,o,"vendor",w->cfg.sources[i].vendor));ADD(yyjson_mut_obj_add_strcpy(d,o,"name",r->name));ADD(yyjson_mut_obj_add_strcpy(d,o,"quality",r->quality==Z3_VALID?"valid":r->quality==Z3_STALE?"stale":"unavailable"));ADD(yyjson_mut_obj_add_int(d,o,"read_code",w->result[i]));ADD(yyjson_mut_obj_add_val(d,o,"fields",fields));for(size_t k=0;k<r->field_count;k++){const z3_field *f=&r->fields[k];yyjson_mut_val *v=NULL;switch(f->value.kind){case Z3_V_INT:v=yyjson_mut_int(d,f->value.as.i);break;case Z3_V_REAL:v=yyjson_mut_real(d,f->value.as.real);break;case Z3_V_STRING:v=yyjson_mut_strcpy(d,f->value.as.text);break;default:v=yyjson_mut_null(d);break;}ADD(v&&yyjson_mut_obj_add_val(d,fields,f->key,v));}if(w->cfg.alerts_enabled){ADD(yyjson_mut_obj_add_bool(d,o,"alert_enabled",w->cfg.policies[i].enabled));yyjson_mut_val *a=yyjson_mut_obj(d);ADD(a&&yyjson_mut_obj_add_val(d,o,"alerts",a));for(size_t k=0;k<w->alarms[i].field_count;k++){const z3_field *f=&w->alarms[i].fields[k];ADD(yyjson_mut_obj_add_int(d,a,f->key,f->value.as.i));}}}
 *out=yyjson_mut_write(d,0,n);yyjson_mut_doc_free(d);return *out?200:503;
 fail:yyjson_mut_doc_free(d);return 503;
 #undef ADD
}
#include "alerts.inc"
#include "derived.inc"
static int start(void *ctx,const z3_host *h){worker *w=ctx;w->host=*h;w->started=time(NULL);for(int i=0;i<w->cfg.count;i++){plan_resource_init(&w->last[i],&w->cfg.sources[i]);int rc=h->publish(h->context,h->identity,&w->last[i]);if(rc)return rc;w->result[i]=Z3_OFFLINE;if(w->cfg.alerts_enabled){alarm_init(&w->alarms[i],&w->cfg.sources[i]);rc=h->publish(h->context,h->identity,&w->alarms[i]);if(rc)return rc;}}for(int i=0;i<w->cfg.count;i++){history_init(&w->histories[i],&w->cfg.sources[i]);int rc=h->publish(h->context,h->identity,&w->histories[i]);if(rc)return rc;}overview_build(w,&w->overview);int rc=h->publish(h->context,h->identity,&w->overview);if(rc)return rc;overview_select_build(w,&w->overview_select);rc=h->publish(h->context,h->identity,&w->overview_select);if(rc)return rc;return z3_stateful_local_open(&w->service,getenv("Z3_CORE_SOCKET"),PLAN_ID,handle,w)?Z3_FAILED:Z3_OK;}
static void stop(void *ctx){worker *w=ctx;z3_stateful_local_close(&w->service);}
static int load(worker *w,int i,z3_resource *r,int64_t now){char path[384],buf[PLAN_FILE_MAX+1];const plan_source *s=&w->cfg.sources[i];plan_resource_init(r,s);snprintf(path,sizeof path,"%s/%s.json",w->cfg.dir,s->id);int fd=open(path,O_RDONLY|O_NONBLOCK|O_NOFOLLOW);if(fd<0)return Z3_OFFLINE;struct stat st;if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_size<=0||st.st_size>PLAN_FILE_MAX){close(fd);return Z3_INVALID;}size_t n=0;while(n<sizeof buf){ssize_t k=read(fd,buf+n,sizeof buf-n);if(k<0){close(fd);return Z3_FAILED;}if(!k)break;n+=(size_t)k;}close(fd);return plan_snapshot_parse(r,s,buf,n,now,w->cfg.stale);}
static void tick(void *ctx){worker *w=ctx;z3_stateful_local_tick(w->service);struct timespec m;if(clock_gettime(CLOCK_MONOTONIC,&m))return;int64_t ms=(int64_t)m.tv_sec*1000+m.tv_nsec/1000000;if(!w->pending&&ms<w->due)return;int i=w->next;if(w->pending){for(i=0;i<w->cfg.count;i++)if(w->pending&(1u<<i))break;w->pending&=~(1u<<i);}z3_resource r;w->result[i]=load(w,i,&r,time(NULL));if(memcmp(&r,&w->last[i],sizeof r)){if(w->host.publish(w->host.context,w->host.identity,&r))exit(3);w->last[i]=r;}if(w->cfg.policies[i].enabled)alarm_update(w,i,&r,time(NULL));derived_publish(w,i,time(NULL));w->next=(i+1)%w->cfg.count;w->due=ms+(int64_t)w->cfg.interval*1000/w->cfg.count;}
int main(int argc,char **argv){if(argc!=2||strcmp(argv[1],"--z3-session-v1"))return 2;static worker w;z3_plugin p={.api_version=Z3_SDK_V2,.id=PLAN_ID,.context=&w,.start=start,.stop=stop};return z3_worker_run_configured(&p,tick,100,schema,configure)?1:0;}
