#include <assert.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "label.h"
#include "container.h"
#include "logger.h"

bool label_lookup(const LabelTable *table, String_View name, Label *out) {
    assert(table != NULL);
    for (size_t i = 0; i < table->count; i++) {
        const Label *l = &table->items[i];
        if (!sv_eq_cstr(name, l->name)) continue;
        if (out) *out = *l;
        return true;
    }
    return false;
}

bool label_define(LabelTable *table, String_View name,
                  SectionKind section, size_t offset) {
    assert(table != NULL);

    if (label_lookup(table, name, NULL)) return false;

    char *copy = strndup(name.data, name.count);
    if (!copy) {
        LOG_ERROR("Malloc failed");
        exit(EXIT_FAILURE);
    }

    Label label = {
        .name    = copy,
        .offset  = offset,
        .section = section,
    };
    da_append(table, label);
    return true;
}

void label_table_free(LabelTable *table) {
    if (!table) return;
    for (size_t i = 0; i < table->count; i++) {
        free(table->items[i].name);
    }
    free(table->items);
    *table = (LabelTable){0};
}
