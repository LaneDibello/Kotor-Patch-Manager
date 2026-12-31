#pragma once
#include "engine.h"
#include <cstring>

// keep the table alive while reading its column names and cells
class TwoDA {
    alignas(4) BYTE table[0x54]{};
public:
    // load the installed table through the game resource system
    explicit TwoDA(const char* name) {
        struct ResRef { char name[16]; } resource{};
        std::memcpy(resource.name, name, strnlen(name, 16));
        gameCall(0x6207E0, table, resource, 0);
        gameCall(0x621E70, table);
    }
    TwoDA(const TwoDA&) = delete;
    TwoDA& operator=(const TwoDA&) = delete;
    // release the table and its strings when reading is complete
    ~TwoDA() { gameCall(0x620920, table); }
    // treat an unavailable table as empty
    int rows() { return member<int>(table, 0x3c) ? member<int>(table, 0x24) : 0; }
    // get the number of columns available to scan
    int columns() { return member<int>(table, 0x28); }
    // read the column name from the native string pool
    const char* name(int columnIndex) {
        return member<char*>(table, 0x48) + member<WORD*>(table, 0x50)[columnIndex];
    }
    // find columns by name so mods can reorder them
    int column(const char* key) {
        if (key && *key && rows())
            for (int columnIndex = 0; columnIndex < columns(); ++columnIndex)
                if (!_stricmp(name(columnIndex), key)) return columnIndex;
        return -1;
    }
    // read a cell or leave a missing optional column blank
    const char* cell(int rowIndex, int columnIndex) {
        if (columnIndex < 0) return "";
        auto strings = member<char*>(table, 0x40);
        auto offsets = member<WORD*>(table, 0x44);
        return strings + offsets[rowIndex * columns() + columnIndex];
    }
};
