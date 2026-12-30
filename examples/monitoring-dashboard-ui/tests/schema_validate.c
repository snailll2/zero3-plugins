#include "ui_settings_schema.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *read_file(const char *path, size_t *length)
{
    FILE *file = fopen(path, "rb");
    if (!file) return NULL;
    if (fseek(file, 0, SEEK_END) || (*length = (size_t)ftell(file), fseek(file, 0, SEEK_SET))) {
        fclose(file);
        return NULL;
    }
    char *data = malloc(*length + 1);
    if (!data) { fclose(file); return NULL; }
    if (fread(data, 1, *length, file) != *length) { free(data); fclose(file); return NULL; }
    data[*length] = '\0';
    fclose(file);
    return data;
}

int main(int argc, char **argv)
{
    assert(argc == 3 || argc == 4);
    size_t global_len = 0, instance_len = 0;
    char *global_json = read_file(argv[1], &global_len);
    char *instance_json = read_file(argv[2], &instance_len);
    assert(global_json && instance_json);
    z3_ui_settings_schema global = {0}, instance = {0};
    assert(z3_ui_settings_decode(&global, "monitoring-dashboard-ui", global_json, global_len) == Z3_OK);
    assert(z3_ui_instance_schema_decode(&instance, "monitoring-dashboard-ui", instance_json, instance_len) == Z3_OK);
    assert(global.schema.count == 4);
    size_t expected = argc == 4 ? (size_t)strtoul(argv[3], NULL, 10) : 19u;
    assert(instance.schema.count == expected);
    z3_ui_settings_schema_clear(&global);
    z3_ui_settings_schema_clear(&instance);
    free(global_json);
    free(instance_json);
    puts("PASS Zero3 global and per-instance settings schema decoder");
    return 0;
}
