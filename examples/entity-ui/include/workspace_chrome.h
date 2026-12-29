#ifndef Z3_WORKSPACE_CHROME_H
#define Z3_WORKSPACE_CHROME_H
#include "z3/workspace.h"
#include "yyjson.h"
/* Optional per-screen visibility flags; missing means original Editor layout. */
#define Z3_CHROME_STATUS "statusbar_visible"
#define Z3_CHROME_HEIGHT "statusbar_height"
#define Z3_CHROME_HEIGHT_MIN 40
#define Z3_CHROME_HEIGHT_MAX 160
#define Z3_CHROME_NAV "navigation_visible"
#define Z3_CHROME_REGION "content_region"
#define Z3_CONTENT_REGION_PACKAGE_CAP 32u
typedef struct {char package[Z3_CONTENT_REGION_PACKAGE_CAP];char component[Z3_ID_SIZE];} z3_content_region_spec;
/* Missing or explicit null selects the normal card page. */
int z3_content_region_parse(yyjson_val *screen,z3_content_region_spec *);
int z3_content_region_for_screen(yyjson_val *root,const char *id,z3_content_region_spec *);
typedef struct {bool status,nav;} z3_chrome_flags;
typedef struct {z3_rect bounds,status,nav,content;} z3_chrome_geometry;
/* All visible preserves exact original pixel geometry. Hidden strips are
 * reclaimed using the SDK planner; this adapter never moves a visible bar to
 * another edge or shrinks its original fixed-coordinate content. */
int z3_chrome_plan(const z3_chrome_geometry *,z3_chrome_flags,z3_chrome_geometry *);
int z3_chrome_plan_sized(const z3_chrome_geometry *,z3_chrome_flags,int height,z3_chrome_geometry *);
int z3_chrome_status_height(yyjson_val *root,int *height);
int z3_chrome_parse(yyjson_val *screen,z3_chrome_flags *);
int z3_chrome_validate(yyjson_val *root);
int z3_chrome_for_screen(yyjson_val *root,const char *id,z3_chrome_flags *);
/* Preserve optional fields for matching screen IDs when an older editor omits
 * them. Incoming explicit values win. Returns NULL copy if no merge needed. */
int z3_chrome_preserve(yyjson_doc *incoming,yyjson_doc *old,yyjson_mut_doc **copy);
#endif
