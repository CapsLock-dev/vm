#ifndef LABEL_H
#define LABEL_H

#include <stdbool.h>
#include <stddef.h>

#include "sv.h"

typedef enum {
    SECTION_TEXT,
    SECTION_DATA,
} SectionKind;

typedef struct {
    char       *name;
    size_t      offset;
    SectionKind section;
} Label;

typedef struct {
    Label *items;
    size_t count;
    size_t capacity;
} LabelTable;

bool label_lookup(const LabelTable *table, String_View name, Label *out);
bool label_define(LabelTable *table, String_View name,
                  SectionKind section, size_t offset);
void label_table_free(LabelTable *table);

#endif // LABEL_H
