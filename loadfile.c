#include "loadfile.h"
#include <stdio.h>
#include <stdlib.h>

int loadFile(const char* filename, uint8_t* memory) {
    FILE* file = fopen(filename, "rb");
    if (!file) {
        return 1;
    }
    
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    
    if (size > 0) {
        fread(memory, 1, size, file);
    }
    
    fclose(file);
    return 0;
}