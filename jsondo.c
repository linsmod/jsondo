#include "cJSON/cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include "jsondo.h"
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
    bool skip_occurrence_check;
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
                      int backward_scan_limit,bool skip_occurrence_check);
void delete_command_file(const char* command_file, int command_count);
int copy_file(const char* src_path, const char* dst_path);
char* trim(char* str);
char* str_replace_all(const char* str, const char* old, const char* new);
char* read_file(const char* filename);
int write_file(const char* filename, const char* content);
int file_exists(const char* filename);
int index_to_line(const char* str, int index);
int find_first_line(char* lines[], int line_count, int start_index, const char* search);
int find_last_line(char* lines[], int line_count, int start_index, const char* search);
bool is_line_text_equal(const char* line1, const char* line2, int line_number);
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
unsigned int hash_trimmed_string(const char* str);
int replace_line_by_line_v2(const char* file_path, char* file_lines[], int line_count,
                           int start_line_no, char* search_lines[], int search_count,
                           char* insert_lines[], int insert_count,
                           int backward_scan_limit,bool skip_occurrence_check,unsigned int (*hash_func)(const char*));

// 主函数
static bool hash_after_trim = 0;

#ifndef JSONDO_NO_MAIN

typedef struct {
    bool use_trimmed_hash;      // -t 参数
    const char* json_string;    // -c 的参数
    const char** input_files;   // -f 的参数
    int input_file_count;
} ProgramOptions;

ProgramOptions parse_options(int argc, char* argv[]) {
    ProgramOptions options = {0};
    
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-t") == 0 || strcmp(argv[i], "--trimmed") == 0) {
            options.use_trimmed_hash = true;
        } 
        else if (strcmp(argv[i], "-p") == 0 || strcmp(argv[i], "--plain") == 0) {
            options.use_trimmed_hash = false;
        }
        else if (strncmp(argv[i], "-t", 2) == 0 && strlen(argv[i]) > 2) {
            options.use_trimmed_hash = true;
        }
        else if (strncmp(argv[i], "-p", 2) == 0 && strlen(argv[i]) > 2) {
            options.use_trimmed_hash = false;
        }
        else if (strcmp(argv[i], "-c") == 0 && i + 1 < argc) {
            options.json_string = argv[++i];
        }
        else if (strcmp(argv[i], "-f") == 0 && i + 1 < argc) {
            // 收集所有文件参数
            int start = i + 1;
            int count = 0;
            
            // 计算文件数量
            for (int j = start; j < argc && argv[j][0] != '-'; j++) {
                count++;
            }
            
            if (count > 0) {
                options.input_files = (const char**)malloc(count * sizeof(char*));
                options.input_file_count = count;
                
                for (int j = 0; j < count; j++) {
                    options.input_files[j] = argv[start + j];
                }
                i += count;
            }
        }
        else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0 ||
                 strcmp(argv[i], "/help") == 0) {
            // 帮助信息在main中处理
        }
    }
    
    return options;
}

void free_options(ProgramOptions* options) {
    if (options->input_files != NULL) {
        free(options->input_files);
        options->input_files = NULL;
    }
}

int main(int argc, char* argv[]) {
    // 创建目录
    MKDIR(".jsondo");

    // 显示帮助信息
    if (argc == 1 || strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
        print_help();
        return 0;
    }

    // 解析参数
    ProgramOptions options = parse_options(argc, argv);
    
    // 设置全局hash模式
    hash_after_trim = options.use_trimmed_hash;
    
    // 执行命令
    int result = 0;
    
    if (options.json_string != NULL) {
        printf("Eval command from JSON string\n");
        result = eval_command(options.json_string, "<inline>");
    }
    else if (options.input_files != NULL && options.input_file_count > 0) {
        int all_success = 1;
        
        for (int i = 0; i < options.input_file_count; i++) {
            const char* command_file = options.input_files[i];
            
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
            
            int file_result = eval_command(json_content, command_file);
            free(json_content);
            
            if (file_result != 0) {
                all_success = 0;
            }
            
            printf("\n");
        }
        
        result = all_success ? 0 : 1;
    }
    else {
        printf("Error: No command specified. Use -f <file> or -c <json>\n");
        print_help();
        result = ERROR();
    }
    
    free_options(&options);
    return result;
}
#endif // JSONDO_NO_MAIN

// 简化帮助信息
void print_help() {
    printf("Usage: jsondo [options] -f <file> [file2...] OR jsondo [options] -c <json>\n");
    printf("\nOptions:\n");
    printf("  -t, --trimmed    Use trimmed text hash when jsondo compare lines (ignore whitespace)\n");
    printf("  -p, --plain      Use plain text hash when jsondo compare lines (default)\n");
    printf("  -h, --help       Show this help\n");
    printf("\nCommands:\n");
    printf("  -f <file>        Execute commands from JSON file(s)\n");
    printf("  -c <json>        Execute command from JSON string\n");
    printf("\nExamples:\n");
    printf("  jsondo -f commands.json\n");
    printf("  jsondo -t -f file1.json file2.json\n");
    printf("  jsondo -c '{\"cmd\":\"replace\", ...}'\n");
    printf("\nFor more: https://github.com/linsmod/jsondo\n");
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

    args.skip_occurrence_check = 0;
    cJSON* skip_occurrence_check_item = cJSON_GetObjectItem(args_json, "skip_occurrence_check");
    if (skip_occurrence_check_item != NULL) {
        if(cJSON_IsNumber(skip_occurrence_check_item))
            args.skip_occurrence_check = skip_occurrence_check_item->valueint==1?true:false;
        else if(cJSON_IsString(skip_occurrence_check_item)){
            if(strcmp(skip_occurrence_check_item->valuestring,"true")==0)
                args.skip_occurrence_check = 1;
            if(strcmp(skip_occurrence_check_item->valuestring,"1")==0)
                args.skip_occurrence_check = 1;
        }
        if(cJSON_IsBool(skip_occurrence_check_item) && cJSON_IsTrue(skip_occurrence_check_item)){
            args.skip_occurrence_check = 1;
        }
    }

    return replace_by_content(args.file, args.old_str, args.startLine, args.new_str,
                             args.backward_scan_limit,args.skip_occurrence_check);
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
    char* file_content = read_file(args.file);
    if (file_content == NULL) {
        printf("  ERROR: Failed to read file: %s\n", args.file);
        return ERROR();
    }
    int file_line_count = 0;
    char** file_lines = split_lines(file_content, &file_line_count);
    if (args.startLine > file_line_count) {
        printf("  ERROR: Start line %d exceeds file length %d\n", args.startLine, file_line_count);
        free_string_array(file_lines, file_line_count);
        free(file_content);
        return ERROR();
    }
    // caculate actual end line no if endLine is negative

    int actual_search_end_line_no = (args.endLine < 0) ?  file_line_count + args.endLine - 1: args.endLine;
    if(actual_search_end_line_no - args.startLine< 0){
        printf("  ERROR: End line %d is less than start line %d\n", actual_search_end_line_no, args.startLine);
        free_string_array(file_lines, file_line_count);
        free(file_content);
        return ERROR();
    }
    if (actual_search_end_line_no > file_line_count) {
        printf("  ERROR: End line %d exceeds file length %d\n", actual_search_end_line_no, file_line_count);
        free_string_array(file_lines, file_line_count);
        free(file_content);
        return ERROR();
    }

    int searching_line_count = actual_search_end_line_no - args.startLine + 1;

    char* generated_command_file = ".jsondo/generated_";
    // use a random file name to avoid conflict
    char* random_str = generate_random_str_with_prefix(generated_command_file,10);
    if(random_str == NULL) {
        printf("  ERROR: Tool internal error.\n");
        free_string_array(file_lines, file_line_count);
        free(file_content);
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

    for (int i = args.startLine; i <= actual_search_end_line_no; i++) {
        size_t line_len = strlen(file_lines[i - 1]);
        size_t needed = line_len + (i < actual_search_end_line_no ? 1 : 0); // +1 for '\n'

        if (current_len + needed > max_len) {
            fprintf(stderr, "  ERROR: old_str truncated (max %zu bytes)\n", max_len);
            free_string_array(file_lines, file_line_count);
            free(file_content);
            return ERROR();
        }
        strcat(replace_args.old_str, file_lines[i - 1]);
        if (i < actual_search_end_line_no) {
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
        free_string_array(file_lines, file_line_count);
        free(file_content);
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
    cJSON_AddStringToObject(args_obj, "skip_occurrence_check", "1");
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
        free_string_array(file_lines, file_line_count);
        free(file_content);
        return ERROR();
    }
    fprintf(cmd_file, "%s", command_str);
    fclose(cmd_file);
    printf("Pending command generated: %s\n", random_str);
    printf("Please preview the %d lines to be replaced:\n", searching_line_count);

    if (searching_line_count <= 20) {
        // 全部打印，无省略
        for (int i = 0; i < searching_line_count; i++) {
            int line_number = args.startLine + i;  // 计算实际行号
            printf("L%d | %s\n", line_number, file_lines[line_number-1]);
        }
    } else {
        // 打印前10行
        for (int i = 0; i < 10; i++) {
            int line_number = args.startLine + i;
            printf("L%d | %s\n", line_number, file_lines[line_number-1]);
        }

        // 打印省略提示
        int omitted = searching_line_count - 20;
        printf("... %d more lines omitted ...\n", omitted);

        // 打印后10行
        int start_of_last_10 = searching_line_count - 10;
        for (int i = start_of_last_10; i < searching_line_count; i++) {
            int line_number = args.startLine + i;
            printf("L%d | %s\n", line_number, file_lines[line_number-1]);
        }
    }

    printf("\n");

    printf("To apply these changes, run: jsondo -f %s\n", random_str);

    free(command_str);
    cJSON_Delete(root);
    free_string_array(file_lines, file_line_count);
    free(file_content);
    return 0;
}
// 文件替换方法：将文件中的指定文本替换为新文本
int replace_by_content(const char* file_path, const char* old_str, int start_line_no, const char* new_str,
                      int backward_scan_limit, bool skip_occurrence_check) {
    if (!file_exists(file_path)) {
        printf("  File not found: %s\n", file_path);
        return ERROR();
    }

    char* content = read_file(file_path);
    if (content == NULL) {
        printf("  Failed to read file: %s\n", file_path);
        return ERROR();
    }

    // 备份原文件内容到 .jsondo/jsondo.lastbackup
    char backup_path[MAX_PATH_LEN];
    snprintf(backup_path, sizeof(backup_path), ".jsondo/jsondo.lastbackup");
    int backup_result = write_file(backup_path, content);
    if (backup_result != 0) {
        printf("  Warning: Failed to create backup file\n");
    }

    // 规范化换行符为\n
    char* normalized_content = str_replace_all(content, "\r\n", "\n");
    char* normalized_old_str = str_replace_all(old_str, "\r\n", "\n");
    char* normalized_new_str = str_replace_all(new_str, "\r\n", "\n");

    int search_count = 0, insert_count = 0;
    char** search_lines = split_special_multiline(file_path, normalized_old_str, &search_count);
    char** insert_lines = split_special_multiline(file_path, normalized_new_str, &insert_count);
    
    // 分割内容为行
    int content_line_count = 0;
    char** file_lines = split_lines(normalized_content, &content_line_count);
    
    int result = replace_line_by_line_v2(file_path, file_lines, content_line_count,
                                     start_line_no, search_lines, search_count,
                                     insert_lines, insert_count,
                                     backward_scan_limit, skip_occurrence_check, hash_string);
    if(result==ERROR_PATTERN_NOT_FOUND && hash_after_trim) {
        printf("Adjusted hash function and retrying...\n");
        result = replace_line_by_line_v2(file_path, file_lines, content_line_count,
                                     start_line_no, search_lines, search_count,
                                     insert_lines, insert_count,
                                     backward_scan_limit, skip_occurrence_check, hash_trimmed_string);
    }
    
    // 释放内存
    
    // 释放内存
    free_string_array(search_lines, search_count);
    free_string_array(insert_lines, insert_count);
    free_string_array(file_lines, content_line_count);
    free(normalized_content);
    free(normalized_old_str);
    free(normalized_new_str);
    free(content);
    
    return result;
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
char* str_replace_first(const char* str, const char* old, const char* new) {
    if (str == NULL || old == NULL || new == NULL) return NULL;
    
    int old_len = strlen(old);
    int new_len = strlen(new);
    
    // 只找第一个匹配
    const char* pos = strstr(str, old);
    if (pos == NULL) {
        // 没找到，返回原字符串的副本
        return strdup(str);
    }
    
    // 只计算一次替换的大小
    int new_size = strlen(str) + (new_len - old_len) + 1;
    char* result = (char*)malloc(new_size);
    if (result == NULL) return NULL;
    
    // 复制第一部分
    int before_len = pos - str;
    memcpy(result, str, before_len);
    
    // 复制新文本
    memcpy(result + before_len, new, new_len);
    
    // 复制剩余部分
    strcpy(result + before_len + new_len, pos + old_len);
    
    return result;
}
char* str_replace_all(const char* str, const char* old, const char* new) {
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
unsigned int hash_trimmed_string(const char* str) {
    if (str == NULL) return 0;
    
    unsigned int hash = 5381;
    int c;
    
    // 跳过头部空白
    while (isspace(*str)) str++;
    
    // 计算hash（不包括尾部空白）
    const char* end = str + strlen(str) - 1;
    while (end >= str && isspace(*end)) end--;
    
    for (const char* p = str; p <= end; p++) {
        c = *p;
        hash = ((hash << 5) + hash) + c;
    }
    
    return hash;
}

int replace_line_by_line_v2(const char* file_path, char* file_lines[], int file_line_count,
                           int start_line_no, char* search_lines[], int search_count,
                           char* insert_lines[], int insert_count,
                           int backward_scan_limit, bool skip_occurrence_check,
                           unsigned int (*hash_func)(const char*)) {
    // 处理负数行号
    int actual_start_line_no = start_line_no;
    if (start_line_no < 0) {
        actual_start_line_no = file_line_count + start_line_no;
    }
    if (actual_start_line_no < 1) actual_start_line_no = 1;

    // 第一步：创建文件行的hash表（带行索引）
    HashTable file_hash_table;
    file_hash_table.count = file_line_count;
    file_hash_table.entries = (HashEntry*)malloc(file_line_count * sizeof(HashEntry));
    if (file_hash_table.entries == NULL) {
        printf("  E: Failed to allocate memory for file lines\n");
        return ERROR();
    }
    
    for (int i = 0; i < file_line_count; i++) {
        file_hash_table.entries[i].hash = hash_func(file_lines[i]);
        file_hash_table.entries[i].line_index = i;
    }

    // 第二步：创建搜索模式的hash数组
    unsigned int* search_hashes = (unsigned int*)malloc(search_count * sizeof(unsigned int));
    if (search_hashes == NULL) {
        printf("  E: Failed to allocate memory for search lines\n");
        free(file_hash_table.entries);
        return ERROR();
    }
    
    for (int i = 0; i < search_count; i++) {
        search_hashes[i] = hash_func(search_lines[i]);
    }

    // 第三步：直接搜索hash序列（不需要字符串转换！）
    int found_start_index = -1;
    
    // 应用 start_line_no 和 backward_scan_limit
    int search_idx_start = actual_start_line_no - 1;  // 转为0-based
    if (search_idx_start < 0) search_idx_start = 0;
    
    // 如果有反向扫描，扩大起始范围
    int search_idx_from = search_idx_start;
    if (backward_scan_limit > 0) {
        search_idx_from = search_idx_start - backward_scan_limit;
        if (search_idx_from < 0) search_idx_from = 0;
    }
    
    // 在指定范围内搜索
    for (int i = search_idx_from; i <= file_line_count - search_count; i++) {
        int matched = 1;
        
        // 检查连续的hash是否匹配
        for (int j = 0; j < search_count; j++) {
            if (file_hash_table.entries[i + j].hash != search_hashes[j]) {
                matched = 0;
                break;
            }
        }
        
        if (matched) {
            // 检查是否在要求的起始行之后（如果是从更早开始搜索的）
            if (i >= search_idx_start) {
                found_start_index = i;
                break;
            } else if (backward_scan_limit > 0 && 
                      i >= search_idx_start - backward_scan_limit) {
                // 在反向扫描范围内找到
                found_start_index = i;
                break;
            }
        }
    }

    // 第四步：如果没找到，提供详细的错误信息
    if (found_start_index == -1) {
        printf("  E: No occurrences found");
        
        // 检查是否至少部分匹配（简化版）
        for (int i = search_idx_from; i < file_line_count; i++) {
            if (file_hash_table.entries[i].hash == search_hashes[0]) {
                printf(" (but found first line match at L%d)", i + 1);
                break;
            }
        }
        printf("\n");
        
        free(file_hash_table.entries);
        free(search_hashes);
        return ERROR_PATTERN_NOT_FOUND;
    } else {
        printf("  I: Occurrences found at L%d\n", found_start_index + 1);
    }

    // 第五步：检查多个匹配（如果要求）
    if (!skip_occurrence_check) {
        // 继续从找到的位置之后搜索
        for (int i = found_start_index + 1; i <= file_line_count - search_count; i++) {
            int matched = 1;
            for (int j = 0; j < search_count; j++) {
                if (file_hash_table.entries[i + j].hash != search_hashes[j]) {
                    matched = 0;
                    break;
                }
            }
            if (matched) {
                printf("  E: Multiple occurrences found in file (also at L%d)\n", i + 1);
                free(file_hash_table.entries);
                free(search_hashes);
                return ERROR();
            }
        }
    }

    // 第六步：验证实际行内容（防止hash冲突）
    for (int i = 0; i < search_count; i++) {
        if (strcmp(file_lines[found_start_index + i], search_lines[i]) != 0) {
            printf("  E: Hash collision detected at L%d\n", found_start_index + i + 1);
            printf("SEARCHING: '%s'\n", search_lines[i]);
            printf("ACTRUALLY: '%s'\n", file_lines[found_start_index + i]);
            free(file_hash_table.entries);
            free(search_hashes);
            return ERROR();
        }
    }

    // 第七步：执行替换（和原来一样）
    FILE* file = fopen(file_path, "w");
    if (file == NULL) {
        printf("  E: Failed to open file for writing: %s\n", file_path);
        free(file_hash_table.entries);
        free(search_hashes);
        return ERROR();
    }

    // 写入开始行之前的内容
    for (int i = 0; i < found_start_index; i++) {
        fprintf(file, "%s", file_lines[i]);
        // 只有不是最后一行才添加换行符
        if (i < found_start_index - 1 || found_start_index < file_line_count) {
            fprintf(file, "\n");
        }
    }

    // 写入插入内容
    for (int i = 0; i < insert_count; i++) {
        fprintf(file, "%s", insert_lines[i]);
        // 如果不是插入内容的最后一行或者是文件末尾，则添加换行符
        if (i < insert_count - 1 || found_start_index + search_count < file_line_count) {
            fprintf(file, "\n");
        }
    }

    // 写入剩余内容
    for (int i = found_start_index + search_count; i < file_line_count; i++) {
        fprintf(file, "%s", file_lines[i]);
        // 只有不是最后一行才添加换行符
        if (i < file_line_count - 1) {
            fprintf(file, "\n");
        }
    }

    fclose(file);
    
    // 释放内存
    free(file_hash_table.entries);
    free(search_hashes);
    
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
