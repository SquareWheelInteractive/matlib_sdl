#include "mat_misc.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

int is_file_extension(const char* filename, const char* extension) {
    size_t file_len = strlen(filename);
    size_t ext_len = strlen(extension);

    if (ext_len > file_len)
        return 0;

    return strcmp(filename + file_len - ext_len, extension) == 0;
}

char* get_file_content(const char* fileName){
    FILE *fp;
    long size = 0;
    char* file_content;
    
    /* Read File to get size */
    fp = fopen(fileName, "rb");
    if(fp == NULL) {
        return NULL;
    }
    fseek(fp, 0L, SEEK_END);
    size = ftell(fp)+1;
    fclose(fp);
    /* Read File for Content */
    fp = fopen(fileName, "r");
    file_content = (char*)memset(malloc(size), '\0', size);
    fread(file_content, 1, size-1, fp);
    fclose(fp);

    return file_content;
}
