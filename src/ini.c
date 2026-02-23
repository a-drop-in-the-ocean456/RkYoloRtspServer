/**
 * ini.c - INI文件解析器底层实现
 * 
 * 这是一个轻量级的INI配置文件解析库，用C语言实现。
 * 提供了从文件流和字符串中解析INI格式配置的核心功能。
 * 
 * 主要功能：
 * - 逐行解析INI文件
 * - 支持节(section)的识别和存储
 * - 支持键值对(name=value)的解析
 * - 支持注释、续行、多行值、BOM等高级特性
 * 
 * 使用流程：
 * 1. 调用 ini_parse() 解析文件 或 ini_parse_string() 解析字符串
 * 2. 解析过程中，每发现一个配置项就会调用用户提供的 handler 回调函数
 * 3. handler 函数负责将解析结果存储到用户的数据结构中
 * 
 * 配置文件格式示例:
 *   [section]           ; 节定义
 *   name=value          ; 键值对
 *   # comment           ; 注释
 */

#if defined(_MSC_VER) && !defined(_CRT_SECURE_NO_WARNINGS)
/**
 * MSVC编译器警告处理
 * 禁用"不安全的函数"警告，因为fopen等函数在MSVC中会报安全警告
 */
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdio.h>      // 标准输入输出库(FILE, fopen, fclose, fgets等)
#include <ctype.h>       // 字符处理函数(isspace等)
#include <string.h>      // 字符串处理函数(strlen, strchr, strncpy等)

#include "ini.h"        // INI解析器接口定义(ini_handler, ini_reader等类型)

// ============================================================================
// 内存分配配置
// 根据INI_USE_STACK和INI_CUSTOM_ALLOCATOR的配置选择内存分配方式
// ============================================================================

#if !INI_USE_STACK
#if INI_CUSTOM_ALLOCATOR
#include <stddef.h>  // 标准类型定义(size_t, NULL等)

// 如果定义了自定义内存分配器，使用自定义的malloc/free/realloc
void* ini_malloc(size_t size);       // 自定义内存分配函数
void ini_free(void* ptr);             // 自定义内存释放函数
void* ini_realloc(void* ptr, size_t size);  // 自定义内存重分配函数
#else
#include <stdlib.h>  // 标准库内存分配函数

// 默认使用标准库的malloc/free/realloc
#define ini_malloc malloc    // 内存分配宏
#define ini_free free        // 内存释放宏
#define ini_realloc realloc  // 内存重分配宏
#endif
#endif

// ============================================================================
// 常量定义 - 配置解析过程中的限制
// ============================================================================

#define MAX_SECTION 50   // 节名称的最大长度(包含结尾null字符)
#define MAX_NAME 50      // 配置项名称的最大长度(包含结尾null字符)

/**
 * 用于ini_parse_string()的字符串解析状态跟踪结构
 * 当从字符串解析INI时，这个结构保存剩余未解析的字符串指针和长度
 */
typedef struct {
    const char* ptr;      // 指向剩余未解析字符串的指针
    size_t num_left;      // 剩余未解析字符的数量
} ini_parse_string_ctx;

/**
 * rstrip - 去除字符串末尾的空白字符
 * @param s 要处理的字符串(在原字符串上修改)
 * @return 处理后的字符串指针
 * 
 * 从字符串末尾向前扫描，将空白字符(空格、制表符、换行等)替换为'\0'
 * 例如: "hello   " -> "hello"
 */
static char* rstrip(char* s)
{
    char* p = s + strlen(s);  // p指向字符串末尾的'\0'
    // 从后向前扫描，遇到空白字符就替换为'\0'
    while (p > s && isspace((unsigned char)(*--p)))
        *p = '\0';
    return s;
}

/**
 * lskip - 跳过字符串开头的空白字符
 * @param s 要处理的字符串
 * @return 指向第一个非空白字符的指针
 * 
 * 从字符串开头向后扫描，跳过空白字符
 * 例如: "   hello" -> "hello"
 */
static char* lskip(const char* s)
{
    // 跳过开头的空白字符
    while (*s && isspace((unsigned char)(*s)))
        s++;
    return (char*)s;
}

/**
 * find_chars_or_comment - 查找指定字符或行内注释
 * @param s 要搜索的字符串
 * @param chars 要查找的目标字符集(如"=:"表示查找=或:)
 * @return 指向第一个匹配字符或注释标记的指针，如果都没找到则指向字符串结尾
 * 
 * 这个函数用于查找行内的分隔符(如=或:)
 * 同时支持行内注释(需要INI_ALLOW_INLINE_COMMENTS启用)
 */
static char* find_chars_or_comment(const char* s, const char* chars)
{
#if INI_ALLOW_INLINE_COMMENTS
    int was_space = 0;  // 标记上一个字符是否是空白
    // 循环条件：字符串未结束 && (chars为空或当前字符不在chars中)
    //         && (不是空白后的注释前缀)
    while (*s && (!chars || !strchr(chars, *s)) &&
           !(was_space && strchr(INI_INLINE_COMMENT_PREFIXES, *s))) {
        was_space = isspace((unsigned char)(*s));  // 标记当前是否为空格
        s++;
    }
#else
    // 不允许行内注释时的简化版本
    while (*s && (!chars || !strchr(chars, *s))) {
        s++;
    }
#endif
    return (char*)s;
}

/**
 * strncpy0 - 安全的字符串复制
 * @param dest 目标缓冲区
 * @param src 源字符串
 * @param size 目标缓冲区大小
 * @return 目标缓冲区指针
 * 
 * 类似于strncpy，但确保结果以'\0'结尾，且不会用'\0'填充剩余空间
 * 这是一个更安全的字符串复制实现
 */
static char* strncpy0(char* dest, const char* src, size_t size)
{
    /* 内部使用循环复制，而不是直接调用strncpy，避免gcc警告 */
    size_t i;
    // 复制字符直到填满缓冲区或源字符串结束
    for (i = 0; i < size - 1 && src[i]; i++)
        dest[i] = src[i];
    dest[i] = '\0';  // 确保以null字符结尾
    return dest;
}

/**
 * ini_parse_stream - 从流中解析INI配置(核心函数)
 * @param reader 读取函数指针(类似于fgets)
 * @param stream 数据流(通常是FILE*)
 * @param handler 处理每个配置项的回调函数
 * @param user 传递给handler的用户数据
 * @return 错误行号，0表示成功，负数表示系统错误
 * 
 * 这是INI解析的主函数，它：
 * 1. 逐行读取数据
 * 2. 识别节([section])和键值对(name=value)
 * 3. 调用handler处理每个有效的配置项
 */
int ini_parse_stream(ini_reader reader, void* stream, ini_handler handler,
                     void* user)
{
    /* 使用栈或堆存储读取的行数据 */
#if INI_USE_STACK
    char line[INI_MAX_LINE];     // 使用栈上的数组存储一行
    size_t max_line = INI_MAX_LINE;
#else
    char* line;                   // 使用堆上分配的内存
    size_t max_line = INI_INITIAL_ALLOC;
#endif

#if INI_ALLOW_REALLOC && !INI_USE_STACK
    char* new_line;   // 重新分配内存后的新缓冲区
    size_t offset;    // 当前已读取的字符数
#endif

    char section[MAX_SECTION] = "";   // 当前处理的节名
    char prev_name[MAX_NAME] = "";    // 上一条配置项的名称(用于多行值)

    char* start;   // 当前行的起始位置
    char* end;     // 行中关键字符的位置
    char* name;    // 配置项名称
    char* value;   // 配置值
    int lineno = 0;    // 当前行号
    int error = 0;     // 错误状态

#if !INI_USE_STACK
    /* 初始化堆内存分配 */
    line = (char*)ini_malloc(INI_INITIAL_ALLOC);
    if (!line) {
        return -2;  // 内存分配失败
    }
#endif

    /* 根据配置选择handler宏，带或不带行号信息 */
#if INI_HANDLER_LINENO
#define HANDLER(u, s, n, v) handler(u, s, n, v, lineno)  // 包含行号
#else
#define HANDLER(u, s, n, v) handler(u, s, n, v)          // 不包含行号
#endif

    /**
     * 主循环：逐行读取并解析INI文件
     * reader函数读取一行数据到line缓冲区
     * 返回NULL表示读取完成或出错
     */
    while (reader(line, (int)max_line, stream) != NULL) {
#if INI_ALLOW_REALLOC && !INI_USE_STACK
        /**
         * 处理超长行：如果一行数据填满了缓冲区
         * 尝试重新分配更大的缓冲区
         */
        offset = strlen(line);
        // 如果行末不是换行符，说明可能还有更多内容
        while (offset == max_line - 1 && line[offset - 1] != '\n') {
            max_line *= 2;  // 扩大缓冲区
            if (max_line > INI_MAX_LINE)
                max_line = INI_MAX_LINE;
            new_line = ini_realloc(line, max_line);
            if (!new_line) {
                ini_free(line);
                return -2;  // 内存分配失败
            }
            line = new_line;
            // 继续读取剩余内容
            if (reader(line + offset, (int)(max_line - offset), stream) == NULL)
                break;
            if (max_line >= INI_MAX_LINE)
                break;
            offset += strlen(line + offset);
        }
#endif

        lineno++;  // 行号加1

        start = line;

#if INI_ALLOW_BOM
        /**
         * 处理UTF-8 BOM (Byte Order Mark)
         * 如果文件第一行以0xEF 0xBB 0xBF开头，跳过这三个字节
         */
        if (lineno == 1 && (unsigned char)start[0] == 0xEF &&
                           (unsigned char)start[1] == 0xBB &&
                           (unsigned char)start[2] == 0xBF) {
            start += 3;  // 跳过BOM
        }
#endif

        // 去除行尾空白和行首空白
        start = lskip(rstrip(start));

        // 检查是否是一行注释
        if (strchr(INI_START_COMMENT_PREFIXES, *start)) {
            /* 行首注释，直接跳过 */
        }
#if INI_ALLOW_MULTILINE
        /**
         * 处理多行值
         * 如果上一行有配置项名称，且当前行有前导空白，则视为上一行的续行
         */
        else if (*prev_name && *start && start > line) {
#if INI_ALLOW_INLINE_COMMENTS
            end = find_chars_or_comment(start, NULL);
            if (*end)
                *end = '\0';
            rstrip(start);
#endif
            /* 非空行有前导空白，视为上一配置项的值的延续(Python configparser风格) */
            if (!HANDLER(user, section, prev_name, start) && !error)
                error = lineno;
        }
#endif
        /**
         * 检查是否是节定义 [section]
         * 格式: [sectionname] 或 [sectionname;comment]
         */
        else if (*start == '[') {
            /* 这是一行节定义 */
            end = find_chars_or_comment(start + 1, "]");  // 查找结束括号
            if (*end == ']') {
                *end = '\0';  // 在']'处截断
                strncpy0(section, start + 1, sizeof(section));  // 复制节名
                *prev_name = '\0';  // 清空上一配置项名称
#if INI_CALL_HANDLER_ON_NEW_SECTION
                /* 如果配置要求在新节时也调用handler */
                if (!HANDLER(user, section, NULL, NULL) && !error)
                    error = lineno;
#endif
            }
            else if (!error) {
                /* 没有找到结束的']'，语法错误 */
                error = lineno;
            }
        }
        /**
         * 处理配置项 name=value 或 name:value
         */
        else if (*start) {
            /* 不是注释，可能是键值对 */
            end = find_chars_or_comment(start, "=:");  // 查找=或:
            if (*end == '=' || *end == ':') {
                *end = '\0';  // 在分隔符处截断
                name = rstrip(start);   // 去除名称末尾空白
                value = end + 1;         // 值从分隔符后开始
#if INI_ALLOW_INLINE_COMMENTS
                /* 处理行内注释 */
                end = find_chars_or_comment(value, NULL);
                if (*end)
                    *end = '\0';
#endif
                value = lskip(value);   // 跳过值开头的空白
                rstrip(value);          // 去除值末尾的空白

                /* 找到有效的键值对，调用handler处理 */
                strncpy0(prev_name, name, sizeof(prev_name));  // 保存名称供续行使用
                if (!HANDLER(user, section, name, value) && !error)
                    error = lineno;
            }
            else if (!error) {
                /* 没有找到=或:，检查是否允许无值的配置项 */
#if INI_ALLOW_NO_VALUE
                *end = '\0';
                name = rstrip(start);
                if (!HANDLER(user, section, name, NULL) && !error)
                    error = lineno;
#else
                error = lineno;  // 不允许无值配置项，报告错误
#endif
            }
        }

#if INI_STOP_ON_FIRST_ERROR
        /* 如果配置要求遇到第一个错误就停止 */
        if (error)
            break;
#endif
    }

#if !INI_USE_STACK
    /* 释放堆内存 */
    ini_free(line);
#endif

    return error;  // 返回错误行号，0表示成功
}

/**
 * ini_parse_file - 从FILE指针解析INI配置
 * @param file 已打开的文件指针
 * @param handler 处理配置项的回调函数
 * @param user 传递给handler的用户数据
 * @return 错误行号
 * 
 * 这是ini_parse_stream的包装函数，使用fgets作为读取函数
 */
int ini_parse_file(FILE* file, ini_handler handler, void* user)
{
    // 将fgets转换为ini_reader类型，然后调用ini_parse_stream
    return ini_parse_stream((ini_reader)fgets, file, handler, user);
}

/**
 * ini_parse - 从文件名解析INI文件
 * @param filename INI文件的路径
 * @param handler 处理配置项的回调函数
 * @param user 传递给handler的用户数据
 * @return 错误行号，-1表示文件无法打开
 * 
 * 这是最常用的入口函数，直接从文件路径解析INI配置
 */
int ini_parse(const char* filename, ini_handler handler, void* user)
{
    FILE* file;       // 文件指针
    int error;        // 错误状态

    // 打开文件(只读模式)
    file = fopen(filename, "r");
    if (!file)
        return -1;  // 文件打开失败

    // 解析文件内容
    error = ini_parse_file(file, handler, user);
    fclose(file);  // 关闭文件
    return error;
}

/**
 * ini_reader_string - 从字符串读取一行的函数
 * @param str 输出缓冲区
 * @param num 缓冲区大小
 * @param stream ini_parse_string_ctx指针，包含待解析的字符串
 * @return 指向str的指针，或NULL表示没有更多数据
 * 
 * 这是fgets的等价函数，用于从字符串中逐行读取
 * 供ini_parse_string()使用
 */
static char* ini_reader_string(char* str, int num, void* stream) {
    ini_parse_string_ctx* ctx = (ini_parse_string_ctx*)stream;
    const char* ctx_ptr = ctx->ptr;      // 当前字符串指针
    size_t ctx_num_left = ctx->num_left; // 剩余字符数
    char* strp = str;                    // 目标指针
    char c;                               // 临时字符变量

    // 如果没有剩余字符或缓冲区太小，返回NULL
    if (ctx_num_left == 0 || num < 2)
        return NULL;

    // 逐字符复制，最多复制num-1个字符
    while (num > 1 && ctx_num_left != 0) {
        c = *ctx_ptr++;       // 读取字符
        ctx_num_left--;       // 剩余字符减1
        *strp++ = c;          // 存入缓冲区
        if (c == '\n')        // 遇到换行符停止
            break;
        num--;
    }

    *strp = '\0';             // 添加字符串结尾
    ctx->ptr = ctx_ptr;       // 更新字符串指针
    ctx->num_left = ctx_num_left;  // 更新剩余字符数
    return str;
}

/**
 * ini_parse_string - 从字符串解析INI配置
 * @param string 包含INI格式内容的字符串
 * @param handler 处理配置项的回调函数
 * @param user 传递给handler的用户数据
 * @return 错误行号
 * 
 * 与ini_parse类似，但从字符串而不是文件读取数据
 * 适用于配置已加载到内存中的情况
 */
int ini_parse_string(const char* string, ini_handler handler, void* user) {
    ini_parse_string_ctx ctx;  // 字符串解析上下文

    ctx.ptr = string;              // 初始化指针
    ctx.num_left = strlen(string); // 计算字符串长度
    // 调用ini_parse_stream，使用自定义的字符串读取函数
    return ini_parse_stream((ini_reader)ini_reader_string, &ctx, handler,
                            user);
}
