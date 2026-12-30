#include "z3/ui_layout.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    assert(argc == 2);
    FILE *file = fopen(argv[1], "rb");
    assert(file);
    assert(!fseek(file, 0, SEEK_END));
    long size = ftell(file);
    assert(size > 0 && size < 4096);
    assert(!fseek(file, 0, SEEK_SET));
    char *json = malloc((size_t)size + 1);
    assert(json);
    assert(fread(json, 1, (size_t)size, file) == (size_t)size);
    fclose(file);
    json[size] = '\0';

    z3_ui_layout layout;
    assert(z3_ui_layout_parse(json, (size_t)size, &layout) == Z3_OK);
    assert(layout.resource_count == 3 && layout.min_resources == 1);
    assert(layout.expandable);
    for (unsigned i = 0; i < 3; ++i)
        assert(strcmp(z3_ui_layout_slot_type(&layout, i), "sensor") == 0);
    char ids[Z3_UI_RESOURCE_SLOTS][Z3_RESOURCE_ID_CAP];
    assert(z3_ui_layout_bindings(&layout,
        "pc.cpu", ids) == Z3_OK);
    assert(strcmp(ids[0], "pc.cpu") == 0);
    assert(z3_ui_layout_bindings(&layout,
        "z3-bind:pc.cpu|pc.gpu|pc.memory|pc.memory", ids) == Z3_INVALID);
    assert(z3_ui_layout_bindings(&layout,"z3-bind:pc.cpu|pc.gpu",ids)==Z3_OK && !ids[2][0]);
    assert(z3_ui_layout_bindings(&layout,"z3-bind:pc.cpu|pc.gpu|pc.power",ids)==Z3_OK);
    assert(z3_ui_layout_bindings(&layout,"z3-bind:pc.cpu||pc.power",ids)==Z3_INVALID);
    assert(z3_ui_layout_bindings(&layout,"z3-bind:pc.cpu|pc.cpu",ids)==Z3_INVALID);
    free(json);
    puts("PASS Zero3 native UI preview parser, optional-slot type map and binding envelope");
    return 0;
}
