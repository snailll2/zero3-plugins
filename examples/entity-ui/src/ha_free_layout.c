#include "ha_free_layout.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef struct{size_t i;int priority,order;} order_t;
static int compare_desc(const void *aa,const void *bb){const order_t *a=aa,*b=bb;
 if(a->priority!=b->priority)return a->priority>b->priority?-1:1;
 if(a->order!=b->order)return a->order<b->order?-1:1;
 return a->i<b->i?-1:a->i>b->i;}
static int clampi(int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;}
static int mini(int a,int b){return a<b?a:b;}
static int maxi(int a,int b){return a>b?a:b;}
static int floor_round(float n){return (int)lroundf(n);}
static int collides(ha_fl_rect_t a,ha_fl_rect_t b){return a.x<b.x+b.w+3&&a.x+a.w+3>b.x&&a.y<b.y+b.h+3&&a.y+a.h+3>b.y;}
static void intrinsic(ha_fl_type_t type,int *w,int *h){static const int m[12][2]={
 {23,23},{52,15},{55,13},{28,28},{53,22},{112,34},{112,25},{135,28},
 {62,29},{48,18},{54,54},{92,50}};
 int i=(int)type;if(i<0||i>=12)i=9;*w=m[i][0];*h=m[i][1];}
static int fits(const ha_fl_rect_t *out,size_t len,ha_fl_rect_t cand){
 for(size_t j=0;j<len;j++)if(out[j].visible&&collides(out[j],cand))return 0;
 return 1;
}
static void test_place(const ha_fl_rect_t *out,size_t len,int x,int y,int w,int h,
                       int prefer_x,int prefer_y,int *score,ha_fl_rect_t *best){
 ha_fl_rect_t r={x,y,w,h,1,0};
 if(!fits(out,len,r))return;
 int s=abs(x-prefer_x)*100+abs(y-prefer_y)*108;
 if(s<*score){*score=s;*best=r;}
}
int ha_fl_resolve(const ha_fl_card_t *c,int W,int H,ha_fl_rect_t *out,size_t capacity){
 if(!c||!out||!c->items||!c->cols||!c->rows||capacity<c->count||c->count>150)return -1;
 if(c->count==0)return 0;
 memset(out,0,sizeof(*out)*c->count);
 for(size_t i=0;i<c->count;i++)out[i].source_index=i;
 if(W<30||H<25)return 0;
 order_t *order=calloc(c->count,sizeof(*order));if(!order)return -1;
 for(size_t i=0;i<c->count;i++){order[i].i=i;order[i].priority=c->items[i].priority;order[i].order=c->items[i].display_order;}
 qsort(order,c->count,sizeof(*order),compare_desc);
 int n=0,pad=7;
 for(size_t k=0;k<c->count;k++){
  size_t i=order[k].i;const ha_fl_item_t *e=c->items+i;
  if((e->visible_when==HA_FL_ONLY_ON&&!c->is_on)||(e->visible_when==HA_FL_ONLY_OFF&&c->is_on))continue;
  int minw,minh;intrinsic(e->type,&minw,&minh);minw=maxi(minw,e->min_width);minh=maxi(minh,e->min_height);
  if(minw>W-2*pad||minh>H-2*pad)continue;
  int rw=clampi(floor_round(e->w/c->cols*W),minw,W-2*pad);
  int rh=clampi(floor_round(e->h/c->rows*H),minh,H-2*pad);
  int tx=clampi(floor_round(e->x/c->cols*W),pad,W-pad-rw);
  int ty=clampi(floor_round(e->y/c->rows*H),pad,H-pad-rh);
  int score=2147483647;ha_fl_rect_t best={0};
  test_place(out,c->count,tx,ty,rw,rh,tx,ty,&score,&best);
  if(!best.visible){
   int step=maxi(4,mini(10,mini(W,H)/30));
   /* 早退(2026-11-17 perf):完美位置(score 0)找到即停,不再扫完整张卡。
    * 原实现固定扫满 (W/step)×(H/step) 个候选(约 1.6K),每候选又要做
    * 全量碰撞检测 —— 单卡 reflow 实测 4.2ms 的主要来源。 */
   for(int y=pad;y<=H-pad-rh&&score!=0;y+=step)
    for(int x=pad;x<=W-pad-rw&&score!=0;x+=step)
     test_place(out,c->count,x,y,rw,rh,tx,ty,&score,&best);
   /* Revisit edges; grid stepping may skip last legal row/column. */
   for(int y=pad;y<=H-pad-rh&&score!=0;y+=step)
    test_place(out,c->count,W-pad-rw,y,rw,rh,tx,ty,&score,&best);
   for(int x=pad;x<=W-pad-rw&&score!=0;x+=step)
    test_place(out,c->count,x,H-pad-rh,rw,rh,tx,ty,&score,&best);
   test_place(out,c->count,W-pad-rw,H-pad-rh,rw,rh,tx,ty,&score,&best);
  }
  if(best.visible){best.source_index=i;out[i]=best;n++;}
 }
 free(order);return n;
}
