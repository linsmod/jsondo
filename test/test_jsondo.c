#include "../jsondo.c"
#include "test_framework.h"
#include <sys/stat.h>

// 测试辅助函数
void setup_test_env() {
    // 创建测试目录
    system("mkdir -p test_data");
    system("mkdir -p .jsondo");
}

void cleanup_test_env() {
    // 清理测试文件
    system("rm -rf test_data");
}

// 创建测试文件
int create_test_file(const char* filename, const char* content) {
    FILE* file = fopen(filename, "w");
    if (file == NULL) return -1;
    fprintf(file, "%s", content);
    fclose(file);
    return 0;
}

// 测试 trim 函数
void test_trim() {
    START_TEST_SUITE("trim");

    char test1[] = "  hello  ";
    char* result1 = trim(test1);
    ASSERT_STR_EQ("hello", result1);

    char test2[] = "\tworld\t";
    char* result2 = trim(test2);
    ASSERT_STR_EQ("world", result2);

    char test3[] = "no spaces";
    char* result3 = trim(test3);
    ASSERT_STR_EQ("no spaces", result3);

    char test4[] = "   multiple   spaces   ";
    char* result4 = trim(test4);
    ASSERT_STR_EQ("multiple   spaces", result4);

    END_TEST_SUITE();
}

// 测试 str_replace_all 函数
void test_str_replace() {
    START_TEST_SUITE("str_replace_all");

    char* result1 = str_replace_all("hello world", "world", "universe");
    ASSERT_STR_EQ("hello universe", result1);
    free(result1);

    char* result2 = str_replace_all("aaa", "a", "b");
    ASSERT_STR_EQ("bbb", result2);
    free(result2);

    char* result3 = str_replace_all("abc", "x", "y");
    ASSERT_STR_EQ("abc", result3);
    free(result3);

    char* result4 = str_replace_all("a b a", "a", "A");
    ASSERT_STR_EQ("A b A", result4);
    free(result4);

    char* result5 = str_replace_all("hello", "l", "ll");
    ASSERT_STR_EQ("hellllo", result5);
    free(result5);

    END_TEST_SUITE();
}

// 测试 split_lines 函数
void test_split_lines() {
    START_TEST_SUITE("split_lines");

    int count;
    char** lines = split_lines("line1\nline2\nline3", &count);
    ASSERT_NUM_EQ(3, count);
    ASSERT_STR_EQ("line1", lines[0]);
    ASSERT_STR_EQ("line2", lines[1]);
    ASSERT_STR_EQ("line3", lines[2]);
    free_string_array(lines, count);

    char** lines2 = split_lines("single line", &count);
    ASSERT_NUM_EQ(1, count);
    ASSERT_STR_EQ("single line", lines2[0]);
    free_string_array(lines2, count);

    char** lines3 = split_lines("line1\nline2\n", &count);
    ASSERT_NUM_EQ(2, count);
    free_string_array(lines3, count);

    char** lines4 = split_lines("", &count);
    ASSERT_NUM_EQ(0, count);
    free_string_array(lines4, count);

    END_TEST_SUITE();
}

// 测试 file_exists 函数
void test_file_exists() {
    START_TEST_SUITE("file_exists");

    setup_test_env();

    ASSERT_FALSE(file_exists("test_data/nonexistent.txt"));

    create_test_file("test_data/test_file.txt", "test content");
    ASSERT_TRUE(file_exists("test_data/test_file.txt"));

    cleanup_test_env();

    END_TEST_SUITE();
}

// 测试 read_file 和 write_file 函数
void test_read_write_file() {
    START_TEST_SUITE("read_write_file");

    setup_test_env();

    const char* content = "Hello, World!\nThis is a test file.\n";
    ASSERT_NUM_EQ(0, write_file("test_data/test_write.txt", content));

    char* read_content = read_file("test_data/test_write.txt");
    ASSERT_STR_EQ(content, read_content);
    free(read_content);

    // 测试读取不存在的文件
    char* null_content = read_file("test_data/nonexistent.txt");
    ASSERT_TRUE(null_content == NULL);

    cleanup_test_env();

    END_TEST_SUITE();
}

// 测试 index_to_line 函数
void test_index_to_line() {
    START_TEST_SUITE("index_to_line");

    ASSERT_NUM_EQ(1, index_to_line("hello", 0));
    ASSERT_NUM_EQ(1, index_to_line("hello", 5));
    ASSERT_NUM_EQ(1, index_to_line("hello\nworld", 0));
    ASSERT_NUM_EQ(1, index_to_line("hello\nworld", 5));
    ASSERT_NUM_EQ(2, index_to_line("hello\nworld", 6));
    ASSERT_NUM_EQ(1, index_to_line("line1\nline2\nline3", 0));
    ASSERT_NUM_EQ(3, index_to_line("line1\nline2\nline3", 15));

    END_TEST_SUITE();
}

// 测试 get_file_extension 函数
void test_get_file_extension() {
    START_TEST_SUITE("get_file_extension");

    char* ext1 = get_file_extension("test.txt");
    ASSERT_STR_EQ("txt", ext1);

    char* ext2 = get_file_extension("/path/to/file.json");
    ASSERT_STR_EQ("json", ext2);

    char* ext3 = get_file_extension("noextension");
    ASSERT_STR_EQ("", ext3);

    char* ext4 = get_file_extension(".hidden");
    ASSERT_STR_EQ("", ext4);

    char* ext5 = get_file_extension("file.with.multiple.dots.c");
    ASSERT_STR_EQ("c", ext5);

    END_TEST_SUITE();
}

// 测试 is_special_extension 函数
void test_is_special_extension() {
    START_TEST_SUITE("is_special_extension");

    ASSERT_TRUE(is_special_extension("js"));
    ASSERT_TRUE(is_special_extension("JS"));
    ASSERT_TRUE(is_special_extension("Js"));
    ASSERT_TRUE(is_special_extension("ts"));
    ASSERT_TRUE(is_special_extension("TS"));
    ASSERT_TRUE(is_special_extension("tsx"));
    ASSERT_TRUE(is_special_extension("TSX"));
    ASSERT_FALSE(is_special_extension("txt"));
    ASSERT_FALSE(is_special_extension("json"));
    ASSERT_FALSE(is_special_extension("c"));

    END_TEST_SUITE();
}

// 测试 copy_file 函数
void test_copy_file() {
    START_TEST_SUITE("copy_file");

    setup_test_env();

    const char* content = "This is content to be copied.\n";
    create_test_file("test_data/source.txt", content);

    ASSERT_NUM_EQ(0, copy_file("test_data/source.txt", "test_data/dest.txt"));

    char* copied_content = read_file("test_data/dest.txt");
    ASSERT_STR_EQ(content, copied_content);
    free(copied_content);

    cleanup_test_env();

    END_TEST_SUITE();
}

// 测试 replace_by_content 函数
void test_replace_by_content() {
    START_TEST_SUITE("replace_by_content");

    setup_test_env();

    // 测试1: 简单替换
    {
        create_test_file("test_data/simple.txt", "Hello World\n");
        int result = replace_by_content("test_data/simple.txt", "Hello World\n", 1, "Hi World\n", 10, false);
        ASSERT_NUM_EQ(0, result);

        char* content = read_file("test_data/simple.txt");
        ASSERT_STR_CONTAINS(content, "Hi World");
        free(content);
    }

    // 测试2: 多行替换
    {
        create_test_file("test_data/multiline.txt", "line1\nline2\nline3\n");
        int result = replace_by_content("test_data/multiline.txt",
                                        "line2\nline3\n",
                                        2,
                                        "new_line2\nnew_line3\n",
                                        10, false);
        ASSERT_NUM_EQ(0, result);

        char* content = read_file("test_data/multiline.txt");
        ASSERT_STR_CONTAINS(content, "new_line2");
        ASSERT_STR_CONTAINS(content, "new_line3");
        free(content);
    }

    // 测试3: 替换不存在的文本
    {
        create_test_file("test_data/notexist.txt", "Hello World\n");
        int result = replace_by_content("test_data/notexist.txt", "Goodbye\n", 1, "Hi\n", 10, false);
        ASSERT_NEQ(0, result);  // 应该失败
    }

    // 测试4: 多个匹配项（应该失败）
    {
        create_test_file("test_data/multiple.txt", "test\ntest\n");
        int result = replace_by_content("test_data/multiple.txt", "test\n", 1, "new\n", 10, false);
        ASSERT_NEQ(0, result);  // 应该失败，因为有多个匹配项
    }

    cleanup_test_env();

    END_TEST_SUITE();
}

// 测试特殊文件的转义换行符处理
void test_special_multiline() {
    START_TEST_SUITE("split_special_multiline");

    setup_test_env();

    // 测试普通文件（普通文件按换行符分割）
    {
        create_test_file("test_data/test.txt", "line1\nline2\n");
        int count;
        char** lines = split_special_multiline("test_data/test.txt", "line1\nline2", &count);
        ASSERT_NUM_EQ(2, count);
        ASSERT_STR_EQ("line1", lines[0]);
        ASSERT_STR_EQ("line2", lines[1]);
        free_string_array(lines, count);
    }

    cleanup_test_env();

    END_TEST_SUITE();
}

// 测试辅助函数：is_ends_with 和 is_starts_with
void test_string_ends_starts() {
    START_TEST_SUITE("string_ends_starts");

    ASSERT_TRUE(is_ends_with("hello.txt", ".txt"));
    ASSERT_TRUE(is_ends_with("hello.json", ".json"));
    ASSERT_FALSE(is_ends_with("hello.txt", ".json"));

    ASSERT_TRUE(is_starts_with("hello world", "hello"));
    ASSERT_TRUE(is_starts_with("test", "test"));
    ASSERT_FALSE(is_starts_with("hello", "world"));

    END_TEST_SUITE();
}

// 测试 read_file 命令
void test_execute_read_file() {
    START_TEST_SUITE("execute_read_file");

    setup_test_env();

    // 创建测试文件
    const char* content = "line1\nline2\nline3\nline4\nline5\n";
    create_test_file("test_data/read_test.txt", content);

    // 测试读取整个文件
    {
        char* json_content = "{\"commands\":[{\"call\":\"read_file\",\"args\":{\"file\":\"test_data/read_test.txt\"}}]}";
        int result = eval_command(json_content, "test_read_1.json");
        ASSERT_NUM_EQ(0, result);
    }

    // 测试带行号读取
    {
        char* json_content = "{\"commands\":[{\"call\":\"read_file\",\"args\":{\"file\":\"test_data/read_test.txt\",\"showLineNo\":true}}]}";
        int result = eval_command(json_content, "test_read_2.json");
        ASSERT_NUM_EQ(0, result);
    }

    // 测试读取指定行范围
    {
        char* json_content = "{\"commands\":[{\"call\":\"read_file\",\"args\":{\"file\":\"test_data/read_test.txt\",\"fromLineNo\":2,\"countOfLines\":2}}]}";
        int result = eval_command(json_content, "test_read_3.json");
        ASSERT_NUM_EQ(0, result);
    }

    cleanup_test_env();

    END_TEST_SUITE();
}

// 测试 rewrite 命令
void test_execute_rewrite() {
    START_TEST_SUITE("execute_rewrite");

    setup_test_env();

    // 创建测试文件
    const char* content = "line1\nline2\nline3\nline4\nline5\n";
    create_test_file("test_data/rewrite_test.txt", content);

    // 测试 rewrite 生成命令文件
    {
        char* json_content = "{\"commands\":[{\"call\":\"rewrite\",\"args\":{\"file\":\"test_data/rewrite_test.txt\",\"startLine\":2,\"endLine\":3,\"new_str\":\"new_line2\\nnew_line3\"}}]}";
        int result = eval_command(json_content, "test_rewrite.json");
        ASSERT_NUM_EQ(0, result);
        // 应该生成一个 .jsondo/generated_ 文件
    }

    cleanup_test_env();

    END_TEST_SUITE();
}

// 测试批量执行命令
void test_batch_commands() {
    START_TEST_SUITE("batch_commands");

    setup_test_env();

    create_test_file("test_data/batch1.txt", "content1\n");
    create_test_file("test_data/batch2.txt", "content2\n");

    // 创建批量命令文件
    char* batch_json = "{\"commands\":["
                       "{\"call\":\"replace_by_content\",\"args\":{\"file\":\"test_data/batch1.txt\",\"old_str\":\"content1\",\"new_str\":\"new_content1\"}},"
                       "{\"call\":\"replace_by_content\",\"args\":{\"file\":\"test_data/batch2.txt\",\"old_str\":\"content2\",\"new_str\":\"new_content2\"}}"
                       "]}";

    write_file("test_data/batch.json", batch_json);
    int result = eval_command(batch_json, "test_data/batch.json");
    ASSERT_NUM_EQ(0, result);

    // 验证替换是否成功
    char* content1 = read_file("test_data/batch1.txt");
    ASSERT_STR_CONTAINS(content1, "new_content1");
    free(content1);

    char* content2 = read_file("test_data/batch2.txt");
    ASSERT_STR_CONTAINS(content2, "new_content2");
    free(content2);

    cleanup_test_env();

    END_TEST_SUITE();
}

// 测试备份功能
void test_backup_functionality() {
    START_TEST_SUITE("backup_functionality");

    setup_test_env();

    create_test_file("test_data/backup_test.txt", "original content\n");

    // 执行替换操作
    int result = replace_by_content("test_data/backup_test.txt", "original content\n", 1, "modified content\n", 10,0);
    ASSERT_NUM_EQ(0, result);

    // 检查备份文件是否存在
    ASSERT_TRUE(file_exists(".jsondo/jsondo.lastbackup"));

    // 检查备份内容
    char* backup_content = read_file(".jsondo/jsondo.lastbackup");
    ASSERT_STR_CONTAINS(backup_content, "original content");
    free(backup_content);

    cleanup_test_env();

    END_TEST_SUITE();
}

// 测试向后扫描功能
void test_backward_scan() {
    START_TEST_SUITE("backward_scan");

    setup_test_env();

    // 创建一个文件，目标行在 startLine 之前
    const char* content = "line1\nline2\nline3\nline4\nline5\n";
    create_test_file("test_data/backward.txt", content);

    // 使用 backward_scan_limit 找到 startLine 之前的内容
    int result = replace_by_content("test_data/backward.txt", "line2\n", 4, "new_line2\n", 5, false);
    ASSERT_NUM_EQ(0, result);

    char* modified = read_file("test_data/backward.txt");
    ASSERT_STR_CONTAINS(modified, "new_line2");
    free(modified);

    cleanup_test_env();

    END_TEST_SUITE();
}

// 测试错误处理
void test_error_handling() {
    START_TEST_SUITE("error_handling");

    setup_test_env();

    // 测试读取不存在的文件
    {
        char* json_content = "{\"commands\":[{\"call\":\"read_file\",\"args\":{\"file\":\"nonexistent.txt\"}}]}";
        int result = eval_command(json_content, "test_error1.json");
        ASSERT_NEQ(0, result);
    }

    // 测试无效的 JSON
    {
        char* invalid_json = "invalid json";
        int result = eval_command(invalid_json, "test_error2.json");
        ASSERT_NEQ(0, result);
    }

    // 测试缺少必需参数
    {
        char* json_content = "{\"commands\":[{\"call\":\"replace_by_content\",\"args\":{}}]}";
        int result = eval_command(json_content, "test_error3.json");
        ASSERT_NEQ(0, result);
    }

    cleanup_test_env();

    END_TEST_SUITE();
}

// 测试负数行号
void test_negative_line_numbers() {
    START_TEST_SUITE("negative_line_numbers");

    setup_test_env();

    // 创建测试文件
    const char* content = "line1\nline2\nline3\nline4\nline5\n";
    create_test_file("test_data/negative_lines.txt", content);

    // 使用负数行号读取最后几行
    {
        char* json_content = "{\"commands\":[{\"call\":\"read_file\",\"args\":{\"file\":\"test_data/negative_lines.txt\",\"fromLineNo\":-2,\"showLineNo\":true}}]}";
        int result = eval_command(json_content, "test_negative_read.json");
        ASSERT_NUM_EQ(0, result);
    }

    cleanup_test_env();

    END_TEST_SUITE();
}

// 测试空行和空文件
void test_empty_lines_and_files() {
    START_TEST_SUITE("empty_lines_and_files");

    setup_test_env();

    // 测试空文件
    {
        create_test_file("test_data/empty.txt", "");
        char* json_content = "{\"commands\":[{\"call\":\"read_file\",\"args\":{\"file\":\"test_data/empty.txt\"}}]}";
        int result = eval_command(json_content, "test_empty_read.json");
        ASSERT_NUM_EQ(0, result);
    }

    // 测试包含空行的文件
    {
        create_test_file("test_data/with_empty.txt", "line1\n\nline3\n");
        int count;
        char** lines = split_lines("line1\n\nline3\n", &count);
        ASSERT_NUM_EQ(3, count);
        ASSERT_STR_EQ("", lines[1]);  // 中间的空行
        free_string_array(lines, count);
    }

    cleanup_test_env();

    END_TEST_SUITE();
}

// 主测试函数
int main(int argc, char* argv[]) {
    printf("\n");
    printf("========================================\n");
    printf("  jsondo Unit Tests\n");
    printf("========================================\n");
    printf("\n");

    // 运行所有测试
    RUN_TEST(test_trim);
    RUN_TEST(test_str_replace);
    RUN_TEST(test_split_lines);
    RUN_TEST(test_file_exists);
    RUN_TEST(test_read_write_file);
    RUN_TEST(test_index_to_line);
    RUN_TEST(test_get_file_extension);
    RUN_TEST(test_is_special_extension);
    RUN_TEST(test_copy_file);
    RUN_TEST(test_replace_by_content);
    RUN_TEST(test_special_multiline);
    RUN_TEST(test_string_ends_starts);
    RUN_TEST(test_execute_read_file);
    RUN_TEST(test_execute_rewrite);
    RUN_TEST(test_batch_commands);
    RUN_TEST(test_backup_functionality);
    RUN_TEST(test_backward_scan);
    RUN_TEST(test_error_handling);
    RUN_TEST(test_negative_line_numbers);
    RUN_TEST(test_empty_lines_and_files);

    // 打印最终结果
    END_TEST_SUITE();

    // 返回测试结果
    return (tests_failed == 0) ? 0 : 1;
}