#ifndef JSONDO_H
#define JSONDO_H

#include <stdbool.h>

// 函数声明
char* trim(char* str);
char* str_replace(const char* str, const char* old, const char* new);
char* read_file(const char* filename);
int write_file(const char* filename, const char* content);
int file_exists(const char* filename);
int index_to_line(const char* str, int index);
int copy_file(const char* src_path, const char* dst_path);
char** split_lines(const char* str, int* count);
char** split_special_multiline(const char* file_path, const char* text, int* count);
void free_string_array(char** array, int count);
char* get_file_extension(const char* file_path);
int is_special_extension(const char* ext);
int is_ends_with(const char* str, const char* suffix);
int is_starts_with(const char* str, const char* prefix);
int replace_by_content(const char* file_path, const char* old_str, int start_line_no, const char* new_str, int backward_scan_limit);
int eval_command(const char* json_content, const char* command_file);

#endif // JSONDO_H
