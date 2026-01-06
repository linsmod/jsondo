#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#include <sys/stat.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "cJSON.h"

#define MAX_PATH_LEN 1024
#define MAX_STR_LEN 65536
#define MAX_LINES 10000
#define MAX_LINE_LEN 4096
#define MAX_COMMANDS 100
#define MAX_SEARCH_MARGIN 50
#define ERROR() -__LINE__

#ifdef _WIN32
#define MKDIR(path) _mkdir(path)
#define STAT_STRUCT struct _stat
#define STAT_FUNC _stat
#else
#define MKDIR(path) mkdir(path, 0755)
#define STAT_STRUCT struct stat
#define STAT_FUNC stat
#endif

// 结构体定义
typedef struct {
    char call[64];
    char* args;  // JSON字符串格式的参数
} Command;

typedef struct {
    char file[MAX_PATH_LEN];
    char old_str[MAX_STR_LEN];
    char new_str[MAX_STR_LEN];
    int startLine;  // 行号，从1开始
    int backward_scan_limit;
} ReplaceByContentArgs;

typedef struct {
    char file[MAX_PATH_LEN];
    int startLine;  // 行号，从1开始
    int endLine;    // 行号，从1开始，-1表示文件末尾
    char new_str[MAX_STR_LEN];
    char startLine_str[MAX_STR_LEN];
    char endLine_str[MAX_STR_LEN];
    int backward_scan_limit;
    int forward_scan_limit;
} ReplaceByLinesArgs;

typedef struct {
    char file[MAX_PATH_LEN];
    int startLine;  // 行号，从1开始
    int endLine;    // 行号，从1开始，-1表示文件末尾
    char new_str[MAX_STR_LEN];
} RewriteArgs;


// 函数声明
void print_help();
int parse_json_file(const char* filename, Command commands[], int* command_count);
int eval_command(const char* json_content, const char* command_file);
int execute_replace_by_content(cJSON* args_json);
int execute_rewrite(cJSON* args_json, const char* title);
int execute_read_file(cJSON* args_json);
int replace_by_content(const char* file_path, const char* old_str, int start_line_no, const char* new_str,
                      int backward_scan_limit);
void delete_command_file(const char* command_file, int command_count);
int copy_file(const char* src_path, const char* dst_path);
char* trim(char* str);
char* str_replace(const char* str, const char* old, const char* new);
char* read_file(const char* filename);
int write_file(const char* filename, const char* content);
int file_exists(const char* filename);
int index_to_line(const char* str, int index);
int find_first_line(char* lines[], int line_count, int start_index, const char* search);
int find_last_line(char* lines[], int line_count, int start_index, const char* search);
bool is_line_text_equal(const char* line1, const char* line2, int line_number);
int replace_line_by_line(const char* file_path, char* file_lines[], int line_count,
                         int start_line_no, char* search_lines[], int search_count,
                         char* insert_lines[], int insert_count,
                         int backward_scan_limit);
char** split_lines(const char* str, int* count);
char** split_special_multiline(const char* file_path, const char* text, int* count);
bool is_multi_lines_equal(char* lines[], int line_count, int start_index, const char* comparing_str);
int locate_multi_lines_forward(char* search_lines[], int search_count, 
                               char* source_lines[], int source_count, 
                               int source_start, int forward);
int locate_multi_lines_backward(char* search_lines[], int search_count, 
                                char* source_lines[], int source_count, 
                                int source_start, int backward);
void free_string_array(char** array, int count);
char* get_file_extension(const char* file_path);
int is_special_extension(const char* ext);
unsigned int hash_string(const char* str);
int replace_line_by_line_v2(const char* file_path, char* file_lines[], int line_count,
                           int start_line_no, char* search_lines[], int search_count,
                           char* insert_lines[], int insert_count,
                           int backward_scan_limit);

// 主函数
#ifndef JSONDO_NO_MAIN
int main(int argc, char* argv[]) {
    // 创建目录
    MKDIR(".jsondo");

    // 显示帮助信息
    if (argc == 1 || strcmp(argv[1], "/help") == 0 || strcmp(argv[1], "-h") == 0) {
        print_help();
        return 0;
    }

    // 解析 -c 参数并直接执行命令 JSON
    if (argc >= 3 && strcmp(argv[1], "-c") == 0) {
        // -c 参数后面应该跟一个 JSON 字符串
        const char* json_content = argv[2];
        
        printf("Eval command from JSON string\n");
        
        int result = eval_command(json_content, "<inline>");
        
        return result == 0 ? 0 : 1;
    }

    // 解析 -f 参数并执行命令文件
    if (argc >= 3 && strcmp(argv[1], "-f") == 0) {
        int all_success = 1;

        // 遍历所有命令文件
        for (int i = 2; i < argc; i++) {
            const char* command_file = argv[i];
            if (!file_exists(command_file)) {
                printf("Command file not found: %s\n", command_file);
                all_success = 0;
                continue;
            }

            char* json_content = read_file(command_file);
            if (json_content == NULL) {
                printf("Failed to read command file: %s\n", command_file);
                all_success = 0;
                continue;
            }

            printf("Eval command from %s\n", command_file);

            int result = eval_command(json_content, command_file);
            free(json_content);

            if (result != 0) {
                all_success = 0;
            }

            printf("\n");
        }

        return all_success ? 0 : 1;
    } else {
        printf("Invalid arguments. Use -f <command_file> to specify the command file.\n");
        return ERROR();
    }

    return 0;
}
#endif // JSONDO_NO_MAIN

// 打印帮助信息
void print_help() {
    printf("Usage: jsondo -f <command_file> OR jsondo -c <json_command>\n");
    printf("  -f <command_file> : Execute commands from a JSON file\n");
    printf("  -c <json_command> : Execute commands from a JSON string\n");
    printf("For more information, please visit https://github.com/linsmod/jsondo\n");
}

// 解析并执行JSON命令
int eval_command(const char* json_content, const char* command_file) {
    cJSON* root = cJSON_Parse(json_content);
    if (root == NULL) {
        printf("Invalid JSON format\n");
        return ERROR();
    }
    
    cJSON* commands_array;
    
    // 检查是否是包含 'commands' 数组的完整格式
    cJSON* possible_commands = cJSON_GetObjectItem(root, "commands");
    if (possible_commands != NULL && cJSON_IsArray(possible_commands)) {
        // 完整格式: {"commands": [...]}
        commands_array = possible_commands;
    } else {
        // 简化格式: 直接是命令对象 {"call": "...", "args": {...}}
        // 将其包装成一个包含一个命令的数组
        commands_array = cJSON_CreateArray();
        cJSON_AddItemToArray(commands_array, root);
        // 注意：这里不释放 root，因为它已经被添加到数组中
    }
    
    int command_count = cJSON_GetArraySize(commands_array);
    
    for (int i = 0; i < command_count; i++) {
        cJSON* command = cJSON_GetArrayItem(commands_array, i);
        if (command == NULL || !cJSON_IsObject(command)) {
            printf("Invalid command at index %d\n", i);
            return ERROR();
        }
        
        cJSON* call_item = cJSON_GetObjectItem(command, "call");
        if (call_item == NULL || !cJSON_IsString(call_item)) {
            printf("Invalid JSON format: missing or invalid 'call' property\n");
            return ERROR();
        }
        
        const char* command_name = call_item->valuestring;
        
        cJSON* args_item = cJSON_GetObjectItem(command, "args");
        if (args_item == NULL || !cJSON_IsObject(args_item)) {
            printf("Invalid JSON format: missing or invalid 'args' object\n");
            return ERROR();
        }

        // 获取可选的title字段
        cJSON* title_item = cJSON_GetObjectItem(command, "title");
        const char* title = (title_item != NULL && cJSON_IsString(title_item)) ? title_item->valuestring : NULL;



        // 根据工具名称执行相应的操作（支持大小写不敏感）
        int ret = 0;
        char lower_tool_name[64] = {0};
        for (int j = 0; command_name[j] && j < 63; j++) {
            lower_tool_name[j] = tolower(command_name[j]);
        }

        if (strcmp(lower_tool_name, "replace_by_content") == 0) {
            if (title != NULL && strlen(title) > 0) {
                printf("  Executing: `%s`\n", title);
            }
            ret = execute_replace_by_content(args_item);
        }else if (strcmp(lower_tool_name, "rewrite") == 0) {
            if (title != NULL && strlen(title) > 0) {
                printf("  Preparing: `%s`\n", title);
            }
            ret = execute_rewrite(args_item, title);
        } else if (strcmp(lower_tool_name, "read_file") == 0) {
            ret = execute_read_file(args_item);
        } else {
            printf("Invalid command specified: %s\n", command_name);
            ret = 0;
        }
        
        if (ret!=0) {
             return ret;
        }
    }
    
    cJSON_Delete(root);
    
    // 只有在所有操作都成功时才删除命令文件
    char backup_path[MAX_PATH_LEN];
    snprintf(backup_path, sizeof(backup_path), ".jsondo/jsondo.lastApplied");
    
    // 复制命令文件到备份位置
    copy_file(command_file, backup_path);
    
    delete_command_file(command_file, command_count);
    return 0;
}

// 删除命令文件
void delete_command_file(const char* command_file,int command_count) {
    if (file_exists(command_file)) {
        remove(command_file);
        printf("  Executed %d commands from %s[deleted].\n", command_count, command_file);
    }
}

// 复制文件（Linux兼容）
int copy_file(const char* src_path, const char* dst_path) {
    FILE* src = fopen(src_path, "rb");
    if (src == NULL) return ERROR();

    // 创建目标目录（如果不存在）
    char dst_dir[MAX_PATH_LEN];
    strncpy(dst_dir, dst_path, sizeof(dst_dir) - 1);
    dst_dir[sizeof(dst_dir) - 1] = '\0';

    // 查找最后一个路径分隔符
    char* last_slash = strrchr(dst_dir, '/');
#ifdef _WIN32
    char* last_backslash = strrchr(dst_dir, '\\');
    if (last_backslash != NULL && (last_slash == NULL || last_backslash > last_slash)) {
        last_slash = last_backslash;
    }
#endif

    if (last_slash != NULL) {
        *last_slash = '\0';
        MKDIR(dst_dir);
    }

    FILE* dst = fopen(dst_path, "wb");
    if (dst == NULL) {
        fclose(src);
        return ERROR();
    }

    char buffer[4096];
    size_t bytes;
    while ((bytes = fread(buffer, 1, sizeof(buffer), src)) > 0) {
        fwrite(buffer, 1, bytes, dst);
    }

    fclose(src);
    fclose(dst);
    return 0;
}

// 执行文件替换操作
int execute_replace_by_content(cJSON* args_json) {
    ReplaceByContentArgs args = {0};

    cJSON* file_item = cJSON_GetObjectItem(args_json, "file");
    if (file_item == NULL || !cJSON_IsString(file_item)) {
        printf("Missing or invalid file parameter\n");
        return ERROR();
    }
    char* temp_file = strdup(file_item->valuestring);
    char* file_trimmed = trim(temp_file);
    strncpy(args.file, file_trimmed, sizeof(args.file) - 1);
    args.file[sizeof(args.file) - 1] = '\0'; // 需要添加
    free(temp_file);

    cJSON* old_str_item = cJSON_GetObjectItem(args_json, "old_str");
    if (old_str_item == NULL || !cJSON_IsString(old_str_item) || strlen(old_str_item->valuestring) == 0){
        printf("Missing or invalid old_str parameter\n");
        return ERROR();
    }
    strncpy(args.old_str, old_str_item->valuestring, sizeof(args.old_str) - 1);

    cJSON* new_str_item = cJSON_GetObjectItem(args_json, "new_str");
    if (new_str_item == NULL || !cJSON_IsString(new_str_item)) {
        printf("Missing or invalid new_str parameter\n");
        return ERROR();
    }
    strncpy(args.new_str, new_str_item->valuestring, sizeof(args.new_str) - 1);

    args.startLine = 0;
    cJSON* start_line_item = cJSON_GetObjectItem(args_json, "startLine");
    if (start_line_item != NULL && cJSON_IsNumber(start_line_item)) {
        args.startLine = start_line_item->valueint;
    }

    args.backward_scan_limit = 10;
    cJSON* backward_item = cJSON_GetObjectItem(args_json, "backward_scan_limit");
    if (backward_item != NULL && cJSON_IsNumber(backward_item)) {
        args.backward_scan_limit = backward_item->valueint;
    }

    return replace_by_content(args.file, args.old_str, args.startLine, args.new_str,
                             args.backward_scan_limit);
}

char* generate_random_str_with_prefix(const char* prefix, int rand_len) {
    if (!prefix || rand_len < 0) return NULL;

    size_t prefix_len = strlen(prefix);
    size_t total_len = prefix_len + (size_t)rand_len;

    char* result = malloc(total_len + 1);
    if (!result) return NULL;

    strcpy(result, prefix);

    static const char charset[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    size_t charset_len = sizeof(charset) - 1;

    for (int i = 0; i < rand_len; i++) {
        result[prefix_len + i] = charset[rand() % charset_len];
    }
    result[total_len] = '\0';

    return result; // 调用者需 free()
}

int execute_rewrite(cJSON* args_json, const char* title) {
    RewriteArgs args = {0};

    cJSON* file_item = cJSON_GetObjectItem(args_json, "file");
    if (file_item == NULL || !cJSON_IsString(file_item)) {
        printf("  ERROR: Missing or invalid file parameter\n");
        return ERROR();
    }
    char* temp_file = strdup(file_item->valuestring);
    char* file_trimmed = trim(temp_file);
    strncpy(args.file, file_trimmed, sizeof(args.file) - 1);
    free(temp_file);

    cJSON* start_line_item = cJSON_GetObjectItem(args_json, "startLine");
    if (start_line_item == NULL || !cJSON_IsNumber(start_line_item)) {
        printf("  ERROR: Missing or invalid startLine parameter\n");
        return ERROR();
    }
    args.startLine = start_line_item->valueint;

    cJSON* end_line_item = cJSON_GetObjectItem(args_json, "endLine");
    if (end_line_item == NULL || !cJSON_IsNumber(end_line_item)) {
        printf("  ERROR: Missing or invalid endLine parameter\n");
        return ERROR();
    }
    args.endLine = end_line_item->valueint;

    cJSON* new_str_item = cJSON_GetObjectItem(args_json, "new_str");
    if (new_str_item == NULL || !cJSON_IsString(new_str_item)) {
        printf("  ERROR: Missing or invalid new_str parameter\n");
        return ERROR();
    }
    // Notify if overflow MAX_STR_LEN
    if (strlen(new_str_item->valuestring) >= sizeof(args.new_str)) {
        printf("  ERROR: new_str length exceeds maximum allowed size %d\n", (int)sizeof(args.new_str));
        return ERROR();
    }

    strncpy(args.new_str, new_str_item->valuestring, sizeof(args.new_str) - 1);

    // get content between startLine and endLine for validation
    char* content = read_file(args.file);
    if (content == NULL) {
        printf("  ERROR: Failed to read file: %s\n", args.file);
        return ERROR();
    }
    int content_line_count = 0;
    char** file_lines = split_lines(content, &content_line_count);
    if (args.startLine > content_line_count) {
        printf("  ERROR: Start line %d exceeds file length %d\n", args.startLine, content_line_count);
        free_string_array(file_lines, content_line_count);
        free(content);
        return ERROR();
    }
    // caculate actual end line no if endLine is negative

    int actual_end_line_no = (args.endLine < 0) ?  content_line_count + args.endLine - 1: args.endLine;
    if(actual_end_line_no - args.startLine< 0){
        printf("  ERROR: End line %d is less than start line %d\n", actual_end_line_no, args.startLine);
        free_string_array(file_lines, content_line_count);
        free(content);
        return ERROR();
    }
    if (actual_end_line_no > content_line_count) {
        printf("  ERROR: End line %d exceeds file length %d\n", actual_end_line_no, content_line_count);
        free_string_array(file_lines, content_line_count);
        free(content);
        return ERROR();
    }

    char* generated_command_file = ".jsondo/generated_";
    // use a random file name to avoid conflict
    char* random_str = generate_random_str_with_prefix(generated_command_file,10);
    if(random_str == NULL) {
        printf("  ERROR: Tool internal error.\n");
        free_string_array(file_lines, content_line_count);
        free(content);
        return ERROR();
    }

    // print lines between startLine and endLine for validation
   
    // Construct a replace_by_content args with the new_str
    ReplaceByContentArgs replace_args = {0};
    size_t file_len = strlen(args.file);
    if (file_len >= sizeof(replace_args.file)) file_len = sizeof(replace_args.file) - 1;
    memcpy(replace_args.file, args.file, file_len);
    replace_args.file[file_len] = '\0';
    // join lines between startLine and endLine as old_str
    replace_args.old_str[0] = '\0'; // 已由 = {0} 保证，可省略

    size_t current_len = 0;
    const size_t max_len = sizeof(replace_args.old_str) - 1;

    for (int i = args.startLine; i <= actual_end_line_no; i++) {
        size_t line_len = strlen(file_lines[i - 1]);
        size_t needed = line_len + (i < actual_end_line_no ? 1 : 0); // +1 for '\n'

        if (current_len + needed > max_len) {
            fprintf(stderr, "  ERROR: old_str truncated (max %zu bytes)\n", max_len);
            free_string_array(file_lines, content_line_count);
            free(content);
            return ERROR();
        }
        strcat(replace_args.old_str, file_lines[i - 1]);
        if (i < actual_end_line_no) {
            strcat(replace_args.old_str, "\n");
        }
        current_len += needed;
    }
    // 确保终止（防御性）
    replace_args.old_str[max_len] = '\0';
    size_t new_str_len = strlen(args.new_str);
    if (new_str_len >= sizeof(replace_args.new_str)) new_str_len = sizeof(replace_args.new_str) - 1;
    memcpy(replace_args.new_str, args.new_str, new_str_len);
    replace_args.new_str[new_str_len] = '\0';

    replace_args.startLine = args.startLine;
    replace_args.backward_scan_limit = 10;

    // Print command to string use cJSON
    FILE* cmd_file = fopen(random_str, "w");
    if (cmd_file == NULL) {
        printf("  ERROR: Failed to create command file: %s\n", random_str);
        free_string_array(file_lines, content_line_count);
        free(content);
        return ERROR();
    }
    // use cJSON to write command
    cJSON* root = cJSON_CreateObject();
    cJSON* commands_array = cJSON_CreateArray();
    cJSON* command_obj = cJSON_CreateObject();
    cJSON_AddStringToObject(command_obj, "call", "replace_by_content");
    // add title to command level if provided
    if (title != NULL && strlen(title) > 0) {
        cJSON_AddStringToObject(command_obj, "title", title);
    }
    cJSON* args_obj = cJSON_CreateObject();
    cJSON_AddStringToObject(args_obj, "file", replace_args.file);
    cJSON_AddStringToObject(args_obj, "old_str", replace_args.old_str);
    cJSON_AddStringToObject(args_obj, "new_str", replace_args.new_str);
    cJSON_AddNumberToObject(args_obj, "startLine", replace_args.startLine);
    cJSON_AddNumberToObject(args_obj, "backward_scan_limit", replace_args.backward_scan_limit);
    cJSON_AddItemToObject(command_obj, "args", args_obj);
    cJSON_AddItemToArray(commands_array, command_obj);
    cJSON_AddItemToObject(root, "commands", commands_array);
    char* command_str = cJSON_Print(root);
    if(!command_str){
        printf("  ERROR: Tool internal error, Failed to print command json.\n");
        free_string_array(file_lines, content_line_count);
        free(content);
        return ERROR();
    }
    fprintf(cmd_file, "%s", command_str);
    fclose(cmd_file);
    printf("Pending command generated: %s\n", random_str);
    printf("Please preview the %d lines to be replaced:\n", actual_end_line_no - args.startLine + 1);
    for(int i=args.startLine;i<=actual_end_line_no;i++){
        printf("L%d | %s\n",i, file_lines[i-1]);
    }
    printf("\n");

    printf("To apply these changes, run: jsondo -f %s\n", random_str);

    free(command_str);
    cJSON_Delete(root);
    free_string_array(file_lines, content_line_count);
    free(content);
    return 0;
}

// 文件替换方法：将文件中的指定文本替换为新文本
int replace_by_content(const char* file_path, const char* old_str, int start_line_no, const char* new_str,
                      int backward_scan_limit) {
    if (!file_exists(file_path)) {
        printf("  File not found: %s\n", file_path);
        return ERROR();
    }

    char* content = read_file(file_path);
    if (content == NULL) {
        printf("  Failed to read file: %s\n", file_path);
        return ERROR();
    }

    // 规范化换行符为\n
    char* normalized_content = str_replace(content, "\r\n", "\n");
    char* normalized_old_str = str_replace(old_str, "\r\n", "\n");

    // 查找旧文本
    char* found = strstr(normalized_content, normalized_old_str);
    if (found == NULL) {
        // printf("debug: normalized_content:\n%s\n", normalized_content);
        // printf("debug: normalized_old_str:\n%s\n", normalized_old_str);
        // 尝试逐行替换
        int search_count = 0, insert_count = 0;
        char** search_lines = split_special_multiline(file_path, normalized_old_str, &search_count);
        char** insert_lines = split_special_multiline(file_path, new_str, &insert_count);

        // 分割内容为行
        int content_line_count = 0;
        char** file_lines = split_lines(normalized_content, &content_line_count);

        int result = replace_line_by_line_v2(file_path, file_lines, content_line_count,
                                         start_line_no, search_lines, search_count,
                                         insert_lines, insert_count,
                                         backward_scan_limit);

        // 释放内存
        free_string_array(search_lines, search_count);
        free_string_array(insert_lines, insert_count);
        free_string_array(file_lines, content_line_count);
        free(normalized_content);
        free(normalized_old_str);
        free(content);

        return result;
    }
    
    // 检查是否有多个匹配项
    char* next_found = strstr(found + strlen(normalized_old_str), normalized_old_str);
    if (next_found != NULL) {
        printf("  Failed to apply this change due to multiple occurrences found in: %s\n", file_path);
        free(normalized_content);
        free(normalized_old_str);
        free(content);
        return ERROR();
    }
    
    // 执行替换
    int index = found - normalized_content;
    char* new_content = str_replace(normalized_content, normalized_old_str, new_str);
    
    // 计算行数和删除/插入的行数
    int line_number = index_to_line(normalized_content, index);
    int old_line_count = 0, new_line_count = 0;
    char** old_lines = split_lines(normalized_old_str, &old_line_count);
    char** new_lines = split_lines(new_str, &new_line_count);
    
    // 备份原文件
    char backup_path[MAX_PATH_LEN];
    snprintf(backup_path, sizeof(backup_path), ".jsondo/jsondo.lastbackup");
    copy_file(file_path, backup_path);

    // 写入新内容
    if (!write_file(file_path, new_content)) {
        printf("  Deleted %d lines, inserted %d lines at L%d\n",
               old_line_count, new_line_count, line_number);
    } else {
        printf("  Failed to write file: %s\n", file_path);
        free_string_array(old_lines, old_line_count);
        free_string_array(new_lines, new_line_count);
        free(new_content);
        free(normalized_content);
        free(normalized_old_str);
        free(content);
        return ERROR();
    }

    // 释放内存
    free_string_array(old_lines, old_line_count);
    free_string_array(new_lines, new_line_count);
    free(new_content);
    free(normalized_content);
    free(normalized_old_str);
    free(content);

    return 0;
}

// 辅助函数实现
// 获取文件扩展名
char* get_file_extension(const char* file_path) {
    const char* dot = strrchr(file_path, '.');
    if (dot == NULL || dot == file_path) return "";
    return (char*)dot + 1;
}

// 检查是否是特定扩展名（不区分大小写）
int is_special_extension(const char* ext) {
    char lower_ext[16] = {0};
    for (int i = 0; ext[i] && i < 15; i++) {
        lower_ext[i] = tolower(ext[i]);
    }
    return (strcmp(lower_ext, "js") == 0 ||
            strcmp(lower_ext, "ts") == 0 ||
            strcmp(lower_ext, "tsx") == 0);
}

char* trim(char* str) {
    if (str == NULL) return NULL;
    
    // 去除尾部空白
    char* end = str + strlen(str) - 1;
    while (end >= str && isspace(*end)) end--;
    *(end + 1) = '\0';
    
    // 去除头部空白
    while (isspace(*str)) str++;
    
    return str;
}

char* str_replace(const char* str, const char* old, const char* new) {
    if (str == NULL || old == NULL || new == NULL) return NULL;
    
    int old_len = strlen(old);
    int new_len = strlen(new);
    
    // 计算新字符串的长度
    int count = 0;
    const char* pos = str;
    while ((pos = strstr(pos, old)) != NULL) {
        count++;
        pos += old_len;
    }
    
    int new_size = strlen(str) + count * (new_len - old_len) + 1;
    char* result = (char*)malloc(new_size);
    if (result == NULL) return NULL;
    
    char* current = result;
    const char* start = str;
    while ((pos = strstr(start, old)) != NULL) {
        int segment_len = pos - start;
        memcpy(current, start, segment_len);
        current += segment_len;
        memcpy(current, new, new_len);
        current += new_len;
        start = pos + old_len;
    }
    
    strcpy(current, start);
    return result;
}

char* read_file(const char* filename) {
    FILE* file = fopen(filename, "rb");
    if (file == NULL) return NULL;
    
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    
    char* content = (char*)malloc(size + 1);
    if (content == NULL) {
        fclose(file);
        return NULL;
    }
    
    if (fread(content, 1, size, file) != size) {
        fclose(file);
        free(content);
        return NULL;
    }
    content[size] = '\0';
    fclose(file);
    
    return content;
}

int write_file(const char* filename, const char* content) {
    FILE* file = fopen(filename, "wb");
    if (file == NULL) return ERROR();
    
    fwrite(content, 1, strlen(content), file);
    fclose(file);

    return 0;
}

int file_exists(const char* filename) {
    STAT_STRUCT buffer;
    return (STAT_FUNC(filename, &buffer) == 0);
}

int index_to_line(const char* str, int index) {
    if (str == NULL || index < 0 || index > (int)strlen(str)) return ERROR();
    
    int line = 1;
    for (int i = 0; i < index; i++) {
        if (str[i] == '\n') line++;
    }
    
    return line;
}

int find_first_line(char* lines[], int line_count, int start_index, const char* search) {
    if (start_index >= line_count) return -1;
    
    for (int i = start_index; i < line_count && i < start_index + 10; i++) {
        char* trimmed_line = trim(strdup(lines[i]));
        char* trimmed_search = trim(strdup(search));
        int result = (strcmp(trimmed_line, trimmed_search) == 0);
        free(trimmed_line);
        free(trimmed_search);
        
        if (result) return i;
    }
    
    return -1;
}

int find_last_line(char* lines[], int line_count, int start_index, const char* search) {
    if (start_index >= line_count) return -1;
    
    for (int i = start_index; i < line_count && i < start_index + 30; i++) {
        // 去除尾部空白比较
        char line_copy[MAX_LINE_LEN];
        strcpy(line_copy, lines[i]);
        char* line_end = line_copy + strlen(line_copy) - 1;
        while (line_end >= line_copy && isspace(*line_end)) line_end--;
        *(line_end + 1) = '\0';
        
        char search_copy[MAX_LINE_LEN];
        strcpy(search_copy, search);
        char* search_end = search_copy + strlen(search_copy) - 1;
        while (search_end >= search_copy && isspace(*search_end)) search_end--;
        *(search_end + 1) = '\0';
        
        if (strcmp(line_copy, search_copy) == 0) return i;
    }
    
    return -1;
}

int is_ends_with(const char* str, const char* suffix) {
    if (!str || !suffix) return ERROR();
    size_t str_len = strlen(str);
    size_t suffix_len = strlen(suffix);
    if (suffix_len > str_len) return ERROR();
    return strcmp(str + str_len - suffix_len, suffix) == 0;
}
int is_starts_with(const char* str, const char* prefix) {
    if (!str || !prefix) return ERROR();               // 空指针 → 返回 0
    
    size_t str_len = strlen(str);
    size_t prefix_len = strlen(prefix);
    
    if (prefix_len > str_len) return ERROR();
    
    return strncmp(str, prefix, prefix_len) == 0;
}

// 比较两行是否相等（line_number是行号，从1开始）
bool is_line_text_equal(const char* line1, const char* line2, int line_number) {
    if (strcmp(line1, line2) == 0) return true;

    if (line_number != -1) {
        printf("==== L%d: This Line is Not Equal ==== \n", line_number);
        printf("SEARCHING: '%s'\n\n", line2);
        printf("ACTRUALLY: '%s'\n\n", line1);
    }

    return false;
}

// 逐行替换方法（start_line_no是行号，从1开始）
// 新搜索逻辑：先从start_line_no往后搜索，找不到则从start_line_no-1往前搜索backward_scan_limit行
int replace_line_by_line(const char* file_path, char* file_lines[], int line_count,
                         int start_line_no, char* search_lines[], int search_count,
                         char* insert_lines[], int insert_count,
                         int backward_scan_limit) {
    // 处理负数行号（从倒数第n行开始）
    int actual_start_line_no = start_line_no;
    if (start_line_no < 0) {
        actual_start_line_no = line_count + start_line_no;
    }
    // startLine=0时，从第1行开始
    if (actual_start_line_no < 1) actual_start_line_no = 1;

    int start_index = -1;

    // 第一阶段：从actual_start_line_no往后搜索到文件末尾
    int start_search_index = actual_start_line_no - 1;
    int possible_candinate_found = 0;
    for (int i = start_search_index; i < line_count; i++) {
        if (strcmp(file_lines[i], search_lines[0]) == 0) {
            start_index = i;
            printf("  I: First line detected at L%d\n", start_index + 1);
            break;
        }
        // 检查是否包含expected内容作为子串
        else if(strlen(search_lines[0])>0 && strstr(file_lines[i], search_lines[0])){
            printf("  D: [Non-exact Match] L%d found '%s' vs expected '%s'\n", 
                i + 1, file_lines[i], search_lines[0]);
                possible_candinate_found++;
        }
        else{
            // printf("  D: L%d: Check '%s' against '%s'\n", i + 1, search_lines[0],file_lines[i]);
        }
    }

    // 第二阶段：如果没找到，从start_line_no-1往前搜索backward_scan_limit行
    if (start_index == -1 && backward_scan_limit > 0) {
        int backward_start = actual_start_line_no - 1 - 1;  // 从start_line_no-1开始
        int backward_end = (backward_start - backward_scan_limit < 0) ? 0 : backward_start - backward_scan_limit + 1;
        for (int i = backward_start; i >= backward_end; i--) {
            if (strcmp(file_lines[i], search_lines[0]) == 0) {
                start_index = i;
                printf("  I: First line matched using backward scan at L%d\n", start_index + 1);
                break;
            }
        }
    }

    if (start_index == -1) {
        // 计算实际搜索的行号范围
        int search_start_line = actual_start_line_no;
        int search_end_line = line_count;
        int searched_backward = 0;
        if (backward_scan_limit > 0) {
            int backward_line_no = actual_start_line_no - 1;
            if (backward_line_no < 1) backward_line_no = 1;
            if (backward_line_no < search_start_line) search_start_line = backward_line_no;
            searched_backward = 1;
        }
        printf("  E: First line mismatch, searched L%d~L%d\n", search_start_line, search_end_line);
        if (searched_backward && actual_start_line_no > search_start_line) {
            printf("     (Also searched backward L%d~L%d)\n", actual_start_line_no, (actual_start_line_no - backward_scan_limit < 1) ? 1 : actual_start_line_no - backward_scan_limit);
        }
        if(possible_candinate_found){
            printf("  D: %d non-exact matches found for first line.\n", possible_candinate_found);
        }
        else{
            printf("SEARCHING: '%s'\n", search_lines[0]);
        }
        return ERROR();
    }
    else{
        
    }

    if (start_index + search_count > line_count) {
        printf("  E: Total lines of searching content is more than rest lines of source\n");
        printf("  Searching lines sum: %d, but %d lines from L%d to source.\n",
               search_count, line_count - (start_index), start_index + 1);
        return ERROR();
    }

    if (search_count > 1) {
        // 检查最后一行：从最后一行的理论位置开始往后搜索到文件末尾
        // 注意：start_index - 1是因为start_index已经是第一行的位置了
        int last_line_theoretical_pos = (start_index - 1) + search_count - 1;
        int end_index = -1;
        for (int i = last_line_theoretical_pos; i < line_count; i++) {
            if (strcmp(file_lines[i], search_lines[search_count - 1]) == 0) {
                end_index = i;
                break;
            }
        }

        if (end_index == -1) {
            printf("  E: Last line mismatch, searched L%d~L%d, search has %d lines\n", last_line_theoretical_pos + 1, line_count, search_count);
            printf("SEARCHING:\n'");
            for(int i=0;i<search_count;i++){
                printf("L%d %s\n",i+1, search_lines[i]);
            }
            printf("'\n");
            printf("ACTRUALLY:\n");
            for(int i=0;i<search_count;i++){
                if(start_index + i < line_count){
                    printf("L%d %s\n",i+1, file_lines[start_index + i]);
                } else {
                    printf("L%d <No Line>\n",i+1);
                }
            }
            return ERROR();
        }

        // 检查其他行
        if (search_count > 2) {
            for (int i = 1; i < search_count - 1; i++) {
                if (is_line_text_equal(file_lines[start_index + i], search_lines[i], -1)) {
                    printf("  Matched first %d lines, but mismatch at L%d\n", i, start_index + i + 1);
                    is_line_text_equal(file_lines[start_index + i], search_lines[i], start_index + i + 1);
                    return ERROR();
                }
            }
        }
    }

    // 所有行匹配，执行替换
    FILE* file = fopen(file_path, "w");
    if (file == NULL) {
        printf("  Failed to open file for writing: %s\n", file_path);
        return ERROR();
    }

    // 写入开始行之前的内容
    for (int i = 0; i < start_index; i++) {
        fprintf(file, "%s\n", file_lines[i]);
    }

    // 写入插入内容
    for (int i = 0; i < insert_count; i++) {
        fprintf(file, "%s\n", insert_lines[i]);
    }

    // 写入剩余内容
    for (int i = start_index + search_count; i < line_count; i++) {
        fprintf(file, "%s\n", file_lines[i]);
    }

    fclose(file);
    return 0;
}

char** split_lines(const char* str, int* count) {
    if (str == NULL) {
        *count = 0;
        return NULL;
    }
    
    // 计算行数
    *count = 0;
    const char* p = str;
    while (*p) {
        if (*p == '\n') (*count)++;
        p++;
    }
    // 如果最后一个字符不是\n，行数加1
    if (p > str && *(p - 1) != '\n') (*count)++;
    
    char** lines = (char**)malloc(*count * sizeof(char*));
    if (lines == NULL) {
        *count = 0;
        return NULL;
    }
    
    // 分割字符串（保留空行）
    char* copy = strdup(str);
    int i = 0;
    char* line_start = copy;
    char* line_end = copy;
    
    while (*line_end != '\0') {
        if (*line_end == '\n') {
            *line_end = '\0';  // 替换\n为\0
            lines[i] = strdup(line_start);
            i++;
            line_start = line_end + 1;  // 移动到下一行开始
        }
        line_end++;
    }
    
    // 处理最后一行（如果字符串不以\n结尾）
    if (line_start <= line_end && *line_start != '\0') {
        lines[i] = strdup(line_start);
        i++;
    }
    
    *count = i;  // 实际行数
    free(copy);
    return lines;
}

char** split_special_multiline(const char* file_path, const char* text, int* count) {
    // 获取文件扩展名
    const char* ext = get_file_extension(file_path);

    // 如果是js/ts/tsx文件，且文本包含反引号，按转义换行符分割
    if (is_special_extension(ext)) {
        // 检查文本中是否包含反引号
        if (strchr(text, '`') != NULL) {
            // 先按 `\n` 分割，然后处理每个 `\r\n`
            int temp_count = 0;
            char** temp_lines = split_lines(text, &temp_count);

            // 计算实际行数（包含转义换行符）
            int actual_count = 0;
            for (int i = 0; i < temp_count; i++) {
                // 查找 \r\n 和 \n 的转义形式
                char* pos = temp_lines[i];
                int has_escaped = 0;
                while ((pos = strstr(pos, "\\r\\n")) != NULL) {
                    actual_count++;
                    pos += 4;
                    has_escaped = 1;
                }
                pos = temp_lines[i];
                while ((pos = strstr(pos, "\\n")) != NULL) {
                    actual_count++;
                    pos += 2;
                    has_escaped = 1;
                }
                if (!has_escaped) {
                    actual_count++;
                }
            }

            // 分配结果数组
            char** result = (char**)malloc((actual_count + 1) * sizeof(char*));
            int result_index = 0;

            for (int i = 0; i < temp_count; i++) {
                char* line = temp_lines[i];
                char* pos = line;
                char* last_pos = line;
                int found = 0;

                // 查找并分割转义换行符
                while ((pos = strstr(pos, "\\r\\n")) != NULL) {
                    int len = pos - last_pos;
                    char* part = (char*)malloc(len + 1);
                    strncpy(part, last_pos, len);
                    part[len] = '\0';
                    result[result_index++] = part;
                    pos += 4;
                    last_pos = pos;
                    found = 1;
                }

                pos = last_pos;
                while ((pos = strstr(pos, "\\n")) != NULL) {
                    int len = pos - last_pos;
                    char* part = (char*)malloc(len + 1);
                    strncpy(part, last_pos, len);
                    part[len] = '\0';
                    result[result_index++] = part;
                    pos += 2;
                    last_pos = pos;
                    found = 1;
                }

                if (!found) {
                    result[result_index++] = strdup(line);
                }
            }

            result[result_index] = NULL;

            // 释放临时数组
            for (int i = 0; i < temp_count; i++) {
                free(temp_lines[i]);
            }
            free(temp_lines);

            *count = result_index;
            return result;
        }
    }

    // 默认按换行符分割
    return split_lines(text, count);
}

bool is_multi_lines_equal(char* lines[], int line_count, int start_index, const char* comparing_str) {
    if (start_index >= line_count) return false;
    
    int compare_count = 0;
    char** compare_lines = split_lines(comparing_str, &compare_count);
    
    if (start_index + compare_count > line_count) {
        free_string_array(compare_lines, compare_count);
        return false;
    }
    
    for (int i = 0; i < compare_count; i++) {
        if (strcmp(lines[start_index + i], compare_lines[i]) != 0) {
            free_string_array(compare_lines, compare_count);
            return false;
        }
    }
    
    free_string_array(compare_lines, compare_count);
    return true;
}

int locate_multi_lines_forward(char* search_lines[], int search_count, 
                               char* source_lines[], int source_count, 
                               int source_start, int forward) {
    if (source_start < 0) source_start = 0;
    
    int range_start = -1;
    int offset = 0;
    
    for (int i = source_start; i < source_count && i < source_start + forward; i++) {
        if (strcmp(source_lines[i], search_lines[offset]) != 0) {
            offset = 0;
            range_start = -1;
            continue;
        } else {
            offset++;
            if (range_start == -1) range_start = i;
        }
        
        if (offset == search_count) break;
    }
    
    return (offset == search_count) ? range_start : -1;
}

int locate_multi_lines_backward(char* search_lines[], int search_count, 
                                char* source_lines[], int source_count, 
                                int source_start, int backward) {
    int range_start = -1;
    int processed = 0;
    int from_line_index = (source_start - backward < 0) ? 0 : source_start - backward;
    
    for (int i = source_start; i >= from_line_index; i--) {
        if (strcmp(source_lines[i], search_lines[search_count - processed - 1]) != 0) {
            processed = 0;
            range_start = -1;
            continue;
        } else {
            processed++;
            range_start = i;
        }
        
        if (processed == search_count) break;
    }
    
    return (processed == search_count) ? range_start : -1;
}

void free_string_array(char** array, int count) {
    if (array == NULL) return;

    for (int i = 0; i < count; i++) {
        if (array[i] != NULL) free(array[i]);
    }

    free(array);
}

// 简单的字符串哈希函数（djb2算法）
unsigned int hash_string(const char* str) {
    unsigned int hash = 5381;
    int c;
    if (str == NULL) return 0;
    
    while ((c = *str++)) {
        hash = ((hash << 5) + hash) + c; /* hash * 33 + c */
    }
    
    return hash;
}

// 逐行替换方法v2：使用hash快速定位多行匹配
// 思路：先将每行转为hash，然后查找hash序列，最后反查回实际行号进行替换
int replace_line_by_line_v2(const char* file_path, char* file_lines[], int line_count,
                           int start_line_no, char* search_lines[], int search_count,
                           char* insert_lines[], int insert_count,
                           int backward_scan_limit) {
    // 处理负数行号（从倒数第n行开始）
    int actual_start_line_no = start_line_no;
    if (start_line_no < 0) {
        actual_start_line_no = line_count + start_line_no;
    }
    // startLine=0时，从第1行开始
    if (actual_start_line_no < 1) actual_start_line_no = 1;

    // 第一步：为所有file_lines生成hash数组
    unsigned int* file_hashes = (unsigned int*)malloc(line_count * sizeof(unsigned int));
    if (file_hashes == NULL) {
        printf("  E: Failed to allocate memory for file lines\n");
        return ERROR();
    }
    for (int i = 0; i < line_count; i++) {
        file_hashes[i] = hash_string(file_lines[i]);
    }

    // 第二步：为search_lines生成hash数组
    unsigned int* search_hashes = (unsigned int*)malloc(search_count * sizeof(unsigned int));
    if (search_hashes == NULL) {
        printf("  E: Failed to allocate memory for search lines\n");
        free(file_hashes);
        return ERROR();
    }
    for (int i = 0; i < search_count; i++) {
        search_hashes[i] = hash_string(search_lines[i]);
    }

    // 第三步：构建hash序列字符串（用特殊分隔符连接）
    // 使用非打印字符作为分隔符，避免与实际hash冲突
    char hash_delim[] = "|";
    
    // 构建文件hash字符串
    char* file_hash_str = NULL;
    size_t file_hash_len = 0;
    for (int i = 0; i < line_count; i++) {
        char hash_str[32];
        int len = snprintf(hash_str, sizeof(hash_str), "%s%u", 
                          (i > 0) ? hash_delim : "", file_hashes[i]);
        file_hash_str = realloc(file_hash_str, file_hash_len + len + 1);
        if (file_hash_str == NULL) {
            printf("  E: Failed to allocate memory for search string\n");
            free(file_hashes);
            free(search_hashes);
            return ERROR();
        }
        memcpy(file_hash_str + file_hash_len, hash_str, len);
        file_hash_len += len;
        file_hash_str[file_hash_len] = '\0';
    }

    // 构建搜索hash字符串
    char* search_hash_str = NULL;
    size_t search_hash_len = 0;
    for (int i = 0; i < search_count; i++) {
        char hash_str[32];
        int len = snprintf(hash_str, sizeof(hash_str), "%s%u", 
                          (i > 0) ? hash_delim : "", search_hashes[i]);
        search_hash_str = realloc(search_hash_str, search_hash_len + len + 1);
        if (search_hash_str == NULL) {
            printf("  E: Failed to allocate memory for search string\n");
            free(file_hashes);
            free(search_hashes);
            free(file_hash_str);
            return ERROR();
        }
        memcpy(search_hash_str + search_hash_len, hash_str, len);
        search_hash_len += len;
        search_hash_str[search_hash_len] = '\0';
    }

    // 第四步：在文件hash字符串中查找搜索hash字符串
    char* hash_found = strstr(file_hash_str, search_hash_str);
    if (hash_found == NULL) {
        // 逐步缩短搜索字符串，定位是哪一行不匹配
        int max_matched = 0;
        for (int i = search_count - 1; i >= 1; i--) {
            // 构建前i行的hash字符串
            char* partial_hash_str = NULL;
            size_t partial_len = 0;
            for (int j = 0; j < i; j++) {
                char hash_str[32];
                int len = snprintf(hash_str, sizeof(hash_str), "%s%u", 
                                  (j > 0) ? hash_delim : "", search_hashes[j]);
                partial_hash_str = realloc(partial_hash_str, partial_len + len + 1);
                if (partial_hash_str == NULL) break;
                memcpy(partial_hash_str + partial_len, hash_str, len);
                partial_len += len;
                partial_hash_str[partial_len] = '\0';
            }
            
            if (partial_hash_str != NULL) {
                char* partial_found = strstr(file_hash_str, partial_hash_str);
                if (partial_found != NULL) {
                    max_matched = i;
                    
                    free(partial_hash_str);
                    break;
                }
                free(partial_hash_str);
            }
        }

        // 计算匹配行在源文件中的位置
        int line_index = -1;
        if (max_matched > 0) {
            // 重新构建前max_matched行的hash字符串
            char* matched_hash_str = NULL;
            size_t matched_len = 0;
            for (int j = 0; j < max_matched; j++) {
                char hash_str[32];
                int len = snprintf(hash_str, sizeof(hash_str), "%s%u", 
                                  (j > 0) ? hash_delim : "", search_hashes[j]);
                matched_hash_str = realloc(matched_hash_str, matched_len + len + 1);
                if (matched_hash_str == NULL) break;
                memcpy(matched_hash_str + matched_len, hash_str, len);
                matched_len += len;
                matched_hash_str[matched_len] = '\0';
            }
            
            if (matched_hash_str != NULL) {
                char* matched_found = strstr(file_hash_str, matched_hash_str);
                if (matched_found != NULL) {
                    // 计算匹配位置在file_hash_str中的偏移
                    size_t matched_offset = matched_found - file_hash_str;
                    // 通过偏移量反推行号
                    int matched_index = 0;
                    size_t pos = 0;
                    while (pos < matched_offset && pos < file_hash_len) {
                        if (strncmp(file_hash_str + pos, hash_delim, strlen(hash_delim)) == 0) {
                            matched_index++;
                        }
                        pos++;
                    }
                    line_index = matched_index;
                }
                free(matched_hash_str);
            }
        }
        
        if (max_matched > 0 && line_index >= 0) {
            printf("  D: Search pattern mismatch, only first %d lines matched\n", max_matched);
            for(int j = max_matched; j < search_count; j++){
                int src_line_no = line_index + j + 1;  // 转为1-based行号
                if(j == max_matched){
                    printf(">>> L%d: '%s' vs '%s'\n", src_line_no, search_lines[j], file_lines[line_index + j]);
                } else {
                    printf("    L%d: '%s' vs '%s'\n", src_line_no, search_lines[j], file_lines[line_index + j]);
                }
            }
            printf("\n");
        } else {
            // 连第一行都匹配不上
            printf("  E: No occurrences found, searched entire file\n");
        }
        free(file_hashes);
        free(search_hashes);
        free(file_hash_str);
        free(search_hash_str);
        return ERROR();
    }
    else{
        printf("  I: Occurrences found at L%ld\n", hash_found - file_hash_str + 1);
    }

    // 检查是否有多个匹配
    char* next_hash_found = strstr(hash_found + strlen(search_hash_str), search_hash_str);
    if (next_hash_found != NULL) {
        printf("  E: Multiple occurrences found in file\n");
        free(file_hashes);
        free(search_hashes);
        free(file_hash_str);
        free(search_hash_str);
        return ERROR();
    }

    // 第五步：计算hash序列的偏移量，反查回实际行号
    // hash_found指向的位置相对于file_hash_str的偏移量
    size_t hash_offset = hash_found - file_hash_str;
    
    // 计算这是第几个hash（通过数分隔符）
    int start_index = 0;
    size_t pos = 0;
    while (pos < hash_offset && pos < file_hash_len) {
        if (strncmp(file_hash_str + pos, hash_delim, strlen(hash_delim)) == 0) {
            start_index++;
        }
        pos++;
    }

    // 第六步：验证实际行内容（防止hash冲突）
    if (start_index + search_count > line_count) {
        printf("  E: Hash match beyond file boundary\n");
        free(file_hashes);
        free(search_hashes);
        free(file_hash_str);
        free(search_hash_str);
        return ERROR();
    }

    for (int i = 0; i < search_count; i++) {
        if (strcmp(file_lines[start_index + i], search_lines[i]) != 0) {
            printf("  E: Mismatch at L%d\n", start_index + i + 1);
            printf("SEARCHING: '%s'\n", search_lines[i]);
            printf("ACTRUALLY: '%s'\n", file_lines[start_index + i]);
            free(file_hashes);
            free(search_hashes);
            free(file_hash_str);
            free(search_hash_str);
            return ERROR();
        }
    }

    // 第七步：执行替换
    FILE* file = fopen(file_path, "w");
    if (file == NULL) {
        printf("  E: Failed to open file for writing: %s\n", file_path);
        free(file_hashes);
        free(search_hashes);
        free(file_hash_str);
        free(search_hash_str);
        return ERROR();
    }

    // 写入开始行之前的内容
    for (int i = 0; i < start_index; i++) {
        fprintf(file, "%s\n", file_lines[i]);
    }

    // 写入插入内容
    for (int i = 0; i < insert_count; i++) {
        fprintf(file, "%s\n", insert_lines[i]);
    }

    // 写入剩余内容
    for (int i = start_index + search_count; i < line_count; i++) {
        fprintf(file, "%s\n", file_lines[i]);
    }

    fclose(file);
    
    // 释放内存
    free(file_hashes);
    free(search_hashes);
    free(file_hash_str);
    free(search_hash_str);
    
    return 0;
}

// 执行读取文件操作
int execute_read_file(cJSON* args_json) {
    char file_path[MAX_PATH_LEN] = {0};

    cJSON* file_item = cJSON_GetObjectItem(args_json, "file");
    if (file_item == NULL || !cJSON_IsString(file_item)) {
        printf("  ERROR: Missing or invalid file parameter\n");
        return ERROR();
    }
    char* temp_file = strdup(file_item->valuestring);
    char* file_trimmed = trim(temp_file);
    strncpy(file_path, file_trimmed, sizeof(file_path) - 1);
    free(temp_file);

    // 获取showLineNo参数，默认为false
    int show_line_no = 0;
    cJSON* show_line_item = cJSON_GetObjectItem(args_json, "showLineNo");
    if (show_line_item != NULL && cJSON_IsBool(show_line_item)) {
        show_line_no = show_line_item->valueint;
    }

    // 获取fromLineNo参数，默认为1
    int from_line_no = 1;
    cJSON* from_line_item = cJSON_GetObjectItem(args_json, "fromLineNo");
    if (from_line_item != NULL && cJSON_IsNumber(from_line_item)) {
        from_line_no = from_line_item->valueint;
    }

    // 获取countOfLines参数，默认为-1（读到文件结束）
    int count_of_lines = -1;
    cJSON* count_item = cJSON_GetObjectItem(args_json, "countOfLines");
    if (count_item != NULL && cJSON_IsNumber(count_item)) {
        count_of_lines = count_item->valueint;
    }

    if (!file_exists(file_path)) {
        printf("  ERROR: File not found: %s\n", file_path);
        return ERROR();
    }

    // 读取文件所有行
    FILE* file = fopen(file_path, "r");
    if (file == NULL) {
        printf("  ERROR: Failed to open file: %s\n", file_path);
        return ERROR();
    }

    char* lines[MAX_LINES];
    int line_count = 0;
    char buffer[MAX_LINE_LEN];

    while (line_count < MAX_LINES && fgets(buffer, sizeof(buffer), file) != NULL) {
        // 移除换行符
        buffer[strcspn(buffer, "\r\n")] = '\0';
        lines[line_count] = strdup(buffer);
        line_count++;
    }
    fclose(file);

    // 计算实际读取的行范围
    int start_index;
    if (from_line_no < 0) {
        // fromLineNo为负数，从倒数开始
        // 例如：fromLineNo = -3 表示从倒数第3行开始
        start_index = line_count + from_line_no;  // from_line_no是负数，相加即倒数
        if (start_index < 0) start_index = 0;
    } else if (from_line_no < 1) {
        // fromLineNo为0，从第1行开始
        start_index = 0;
    } else {
        start_index = from_line_no - 1;
    }

    if (start_index >= line_count) {
        // 起始行超出文件范围，无内容输出
        for (int i = 0; i < line_count; i++) free(lines[i]);
        return 0; // Empty content is OK
    }

    int end_index;
    if (count_of_lines == -1) {
        end_index = line_count;
    } else {
        end_index = start_index + count_of_lines;
    }

    // 确保不超过文件末尾
    if (end_index > line_count) {
        end_index = line_count;
    }

    // 输出文件内容
    // printf("READ_FILE_OUTPUT:\n");
    for (int i = start_index; i < end_index; i++) {
        if (show_line_no) {
            printf("L%d %s\n", i + 1, lines[i]);
        } else {
            printf("%s\n", lines[i]);
        }
    }

    // 释放内存
    for (int i = 0; i < line_count; i++) free(lines[i]);

    return 0;
}