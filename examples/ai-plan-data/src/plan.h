#pragma once
#include <z3/resource.h>
#define PLAN_ID "ai-plan-data"
#define PLAN_TYPE "ai_plan_usage"
#define PLAN_MAX 8
#define PLAN_FILE_MAX 8192
typedef struct {char id[49],vendor[25],name[80];} plan_source;
typedef struct {bool enabled; unsigned warning,critical,forecast_minutes;} plan_alarm_policy;
typedef struct {int count; unsigned interval, stale, warning, critical, forecast_minutes; bool alerts_enabled; char dir[256]; plan_source sources[PLAN_MAX]; plan_alarm_policy policies[PLAN_MAX];} plan_config;
int plan_config_parse(plan_config *,const char *,size_t);
void plan_resource_init(z3_resource *,const plan_source *);
int plan_snapshot_parse(z3_resource *,const plan_source *,const char *,size_t,int64_t,unsigned);
