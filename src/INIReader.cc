/**
 * INIReader.cc - INI配置文件读取器实现
 * 
 * 这个文件实现了INIReader类，用于解析和读取INI格式的配置文件。
 * INI文件是一种常见的配置文件格式，结构如下：
 *   [section]
 *   key=value
 * 
 * ============================================================================
 * 本项目使用的配置文件: configs/config.ini
 * 使用方法(在main.cc中):
 *   INIReader configs("./configs/config.ini");
 *   std::string level = configs.Get("log", "level", "NOTICE");
 *   long port = configs.GetInteger("server", "rtsp_port", 8554);
 * ============================================================================
 * 
 * 配置文件示例 (configs/config.ini):
 * ```ini
 * [rknn]
 * model_path = model/yolov5m.rknn    ; YOLO模型文件路径
 * rknn_thread = 3                     ; RKNN推理线程数
 * 
 * [log]
 * level = NOTICE                      ; 日志级别: DEBUG, INFO, NOTICE, ERROR
 * 
 * [video]
 * width = 640                         ; 视频宽度
 * height = 480                         ; 视频高度
 * fps = 30                             ; 帧率
 * fix_qp = 23                          ; 固定QP值
 * device = /dev/video0                ; 视频设备路径
 * 
 * [server]
 * rtsp_port = 8554                    ; RTSP服务端口
 * stream_name = unicast               ; 流名称
 * max_buf_size = 200000               ; 最大缓冲区大小
 * max_packet_size = 1500              ; 最大包大小
 * http_enable = false                 ; 是否启用HTTP
 * http_port = 8000                    ; HTTP服务端口
 * bitrate = 1440                      ; 视频码率(kbps)
 * ```
 * 
 * 本类支持：
 * - 从文件或字符串解析INI内容
 * - 获取字符串、整数、64位整数、无符号整数、浮点数、布尔值等类型的配置值
 * - 支持大小写不敏感的键名查找
 * - 支持配置项存在性检查
 * - 支持节(section)存在性检查
 */

#include <algorithm>    // 提供通用算法(如std::transform用于字符串转换)
#include <cctype>       // 提供字符处理函数(如tolower)
#include <cstdlib>      // 提供C标准库函数(如strtol, strtod)
#include "ini.h"        // INI解析底层实现
#include "INIReader.h"  // INIReader类声明

using std::string;  // 使用std::string的别名

/**
 * INIReader构造函数 - 从文件解析INI配置
 * 参数 filename: INI配置文件的路径
 * 
 * 构造函数调用底层的ini_parse函数开始解析INI文件。
 * 解析结果(错误码)存储在_error成员变量中。
 * 0表示解析成功，非0表示发生错误。
 */

// =================== 构造函数重载解释 ===================
//
// 第67行和第81行都是构造函数，但它们不是写错了！
// 这是 C++ 的构造函数重载（Constructor Overloading）
//
// =================== 什么是构造函数重载？ ===================
//
// 构造函数重载是指：
//   - 同一个类可以定义多个构造函数
//   - 只要参数列表不同（参数个数或类型不同）
//   - 编译器会根据传入的参数决定调用哪个构造函数
//
// 优点：
//   - 提供多种创建对象的方式
//   - 满足不同的初始化需求
//   - 代码更灵活
//
// =================== 两个构造函数的区别 ===================
//
// 第67行：INIReader(const string& filename)
//   - 参数：filename（文件名，string 类型）
//   - 用途：从文件读取INI配置
//   - 调用：ini_parse() 解析文件
//   - 使用示例：INIReader reader("config.ini");
//
// 第81行：INIReader(const char* buffer, size_t buffer_size)
//   - 参数1：buffer（字符缓冲区，const char* 类型）
//   - 参数2：buffer_size（缓冲区大小，size_t 类型）
//   - 用途：从内存中的字符串读取INI配置
//   - 调用：ini_parse_string() 解析字符串
//   - 使用示例：INIReader reader(buf, len);
//
// =================== 为什么需要两个构造函数？ ===================
//
// 场景1：从文件读取
//   - 配置文件保存在磁盘上
//   - 使用第67行的构造函数
//   - INIReader reader("config.ini");
//
// 场景2：从内存读取
//   - 配置数据来自网络、数据库、内存
//   - 不需要先写入文件
//   - 使用第81行的构造函数
//   - INIReader reader(buffer, size);
//
// 本项目的使用方式：
//   INIReader reader("./configs/config.ini");
//   - 使用的是第67行的构造函数（从文件读取）
//
INIReader::INIReader(const string& filename)
{
    // 调用ini_parse解析文件，ValueHandler作为回调函数处理每个键值对
    _error = ini_parse(filename.c_str(), ValueHandler, this);
}

/**
 * INIReader构造函数 - 从字符串解析INI配置
 * 参数 buffer: 包含INI内容的字符缓冲区
 * 参数 buffer_size: 缓冲区大小
 * 
 * 当配置文件不存在但已有INI格式的字符串内容时使用。
 * 适用于内存中已有配置数据或从网络获取配置的场景。
 */

// =================== 第二个构造函数说明 ===================
//
// 第81行：INIReader::INIReader(const char* buffer, size_t buffer_size)
//
// 这个构造函数用于从内存中的字符串解析INI配置：
//
// 参数说明：
//   - buffer：const char* 类型
//     - 指向字符数组的指针
//     - 包含INI格式的文本内容
//   - buffer_size：size_t 类型
//     - 缓冲区的大小（字节数）
//
// 使用场景：
//   1. 配置数据来自网络（HTTP响应、TCP传输）
//   2. 配置数据存储在数据库中
//   3. 配置数据嵌入在程序代码中
//   4. 测试时直接使用字符串
//
// 与第一个构造函数的区别：
//   - 第一个：从文件读取（需要文件系统）
//   - 第二个：从内存读取（不需要文件系统）
//
// 使用示例：
//   const char* ini_content = "[section]\nkey=value";
//   INIReader reader(ini_content, strlen(ini_content));
//
INIReader::INIReader(const char *buffer, size_t buffer_size)
{
    // 将字符缓冲区转换为string对象
    string content(buffer, buffer_size);
    // 调用ini_parse_string解析字符串内容
    _error = ini_parse_string(content.c_str(), ValueHandler, this);
}

/**
 * 获取解析错误码
 * 返回值: 0表示解析成功，非0表示错误(详见ini.h中的错误定义)
 */
int INIReader::ParseError() const
{
    return _error;  // 返回构造函数中存储的解析错误码
}

/**
 * 获取配置项的字符串值(通用方法)
 * 参数 section: 配置节名称
 * 参数 name: 配置项名称
 * 参数 default_value: 当配置项不存在时返回的默认值
 * 返回值: 配置项的值，如果不存在则返回默认值
 */
string INIReader::Get(const string& section, const string& name, const string& default_value) const
{
    // 将section和name组合成查找键
    string key = MakeKey(section, name);
    // 使用find而不是at是为了兼容C++11之前的编译器
    // 如果键存在则返回对应值，否则返回默认值
    return _values.count(key) ? _values.find(key)->second : default_value;
}

/**
 * 获取配置项的字符串值
 * 参数 section: 配置节名称
 * 参数 name: 配置项名称
 * 参数 default_value: 默认值
 * 返回值: 配置项的值，如果为空或不存在则返回默认值
 * 
 * 与Get()的区别：即使配置项存在但值为空字符串，也会返回默认值
 */
string INIReader::GetString(const string& section, const string& name, const string& default_value) const
{
    // 先调用Get获取原始值
    const string str = Get(section, name, "");
    // 如果值为空则返回默认值，否则返回原值
    return str.empty() ? default_value : str;
}

/**
 * 获取配置项的整数值(long类型)
 * 参数 section: 配置节名称
 * 参数 name: 配置项名称
 * 参数 default_value: 默认值
 * 返回值: 配置项解析后的整数值，如果解析失败则返回默认值
 * 
 * 支持十进制(如"1234")和十六进制(如"0x4D2")格式
 */
long INIReader::GetInteger(const string& section, const string& name, long default_value) const
{
    // 获取字符串形式的值
    string valstr = Get(section, name, "");
    // 转换为C风格字符串供strtol使用
    const char* value = valstr.c_str();
    char* end;
    // strtol自动识别十进制和十六进制(前缀0x)
    // 第三个参数0表示让函数自动检测进制
    long n = strtol(value, &end, 0);
    // 只有当成功解析了至少一个字符时才返回解析结果，否则返回默认值
    return end > value ? n : default_value;
}

/**
 * 获取配置项的64位整数值(int64_t类型)
 * 参数 section: 配置节名称
 * 参数 name: 配置项名称
 * 参数 default_value: 默认值
 * 返回值: 配置项解析后的64位整数值，如果解析失败则返回默认值
 * 
 * 用于需要大整数范围的配置项(如时间戳、高位宽数值)
 */
INI_API int64_t INIReader::GetInteger64(const std::string& section, const std::string& name, int64_t default_value) const
{
    string valstr = Get(section, name, "");
    const char* value = valstr.c_str();
    char* end;
    // strtoll用于解析64位整数
    int64_t n = strtoll(value, &end, 0);
    return end > value ? n : default_value;
}

/**
 * 获取配置项的无符号整数值(unsigned long类型)
 * 参数 section: 配置节名称
 * 参数 name: 配置项名称
 * 参数 default_value: 默认值
 * 返回值: 配置项解析后的无符号整数值，如果解析失败则返回默认值
 * 
 * 用于表示非负整数(如端口号、大小等)
 */
unsigned long INIReader::GetUnsigned(const string& section, const string& name, unsigned long default_value) const
{
    string valstr = Get(section, name, "");
    const char* value = valstr.c_str();
    char* end;
    // strtoul用于解析无符号长整数
    unsigned long n = strtoul(value, &end, 0);
    return end > value ? n : default_value;
}

/**
 * 获取配置项的64位无符号整数值(uint64_t类型)
 * 参数 section: 配置节名称
 * 参数 name: 配置项名称
 * 参数 default_value: 默认值
 * 返回值: 配置项解析后的64位无符号整数值，如果解析失败则返回默认值
 * 
 * 用于需要大范围无符号整数的配置项
 */
INI_API uint64_t INIReader::GetUnsigned64(const std::string& section, const std::string& name, uint64_t default_value) const
{
    string valstr = Get(section, name, "");
    const char* value = valstr.c_str();
    char* end;
    // strtoull用于解析64位无符号整数
    uint64_t n = strtoull(value, &end, 0);
    return end > value ? n : default_value;
}

/**
 * 获取配置项的浮点数值(double类型)
 * 参数 section: 配置节名称
 * 参数 name: 配置项名称
 * 参数 default_value: 默认值
 * 返回值: 配置项解析后的浮点数值，如果解析失败则返回默认值
 * 
 * 支持标准浮点数格式(如"3.14"、"1e-5")
 */
double INIReader::GetReal(const string& section, const string& name, double default_value) const
{
    string valstr = Get(section, name, "");
    const char* value = valstr.c_str();
    char* end;
    // strtod解析双精度浮点数
    double n = strtod(value, &end);
    return end > value ? n : default_value;
}

/**
 * 获取配置项的布尔值
 * 参数 section: 配置节名称
 * 参数 name: 配置项名称
 * 参数 default_value: 默认值(当无法识别配置值时返回)
 * 返回值: 配置项解析后的布尔值
 * 
 * 识别以下字符串为true: "true", "yes", "on", "1"
 * 识别以下字符串为false: "false", "no", "off", "0"
 * 比较时不区分大小写
 */
bool INIReader::GetBoolean(const string& section, const string& name, bool default_value) const
{
    string valstr = Get(section, name, "");
    // 将字符串转换为小写，使比较不区分大小写
    std::transform(valstr.begin(), valstr.end(), valstr.begin(),
                   [](const unsigned char& ch) { return static_cast<unsigned char>(::tolower(ch)); });
    // 检查是否为true的值
    if (valstr == "true" || valstr == "yes" || valstr == "on" || valstr == "1")
        return true;
    // 检查是否为false的值
    else if (valstr == "false" || valstr == "no" || valstr == "off" || valstr == "0")
        return false;
    // 无法识别时返回默认值
    else
        return default_value;
}

/**
 * 检查指定节是否存在
 * 参数 section: 配置节名称
 * 返回值: 如果节存在则返回true，否则返回false
 * 
 * 注意：即使节中没有配置项，只要节标题存在就返回true
 */
bool INIReader::HasSection(const string& section) const
{
    // 创建节的键(带尾部等号)
    const string key = MakeKey(section, "");
    // 使用lower_bound查找第一个不小于key的元素
    std::map<string, string>::const_iterator pos = _values.lower_bound(key);
    // 如果到了末尾，说明没有匹配的节
    if (pos == _values.end())
        return false;
    // 检查找到的键是否以section开头(即检查节是否存在)
    return pos->first.compare(0, key.length(), key) == 0;
}

/**
 * 检查指定配置项是否存在
 * 参数 section: 配置节名称
 * 参数 name: 配置项名称
 * 返回值: 如果配置项存在则返回true，否则返回false
 */
bool INIReader::HasValue(const string& section, const string& name) const
{
    string key = MakeKey(section, name);
    // 使用count检查键是否存在(比find更高效)
    return _values.count(key);
}

/**
 * 生成用于内部存储和查找的键
 * 参数 section: 配置节名称
 * 参数 name: 配置项名称
 * 返回值: 格式为"section=name"的小写键字符串
 * 
 * 这个方法将节名和配置项名组合成一个唯一的键，
 * 同时将键转换为小写以实现大小写不敏感的查找。
 */
string INIReader::MakeKey(const string& section, const string& name)
{
    // 组合section和name，中间用等号分隔
    string key = section + "=" + name;
    // 将整个键转换为小写，使查找不区分大小写
    std::transform(key.begin(), key.end(), key.begin(),
                   [](const unsigned char& ch) { return static_cast<unsigned char>(::tolower(ch)); });
    return key;
}

/**
 * INI解析回调函数 - 由底层ini_parse调用
 * 参数 user: 用户数据(传入的是INIReader对象的this指针)
 * 参数 section: 当前解析到的节名
 * 参数 name: 当前解析到的配置项名
 * 参数 value: 当前解析到的配置值
 * 返回值: 1表示继续解析，0表示停止解析
 * 
 * 这是ini_parse函数的回调函数，每解析完一个键值对就会被调用一次。
 * 它将解析到的数据存储到INIReader对象的_values映射中。
 */
int INIReader::ValueHandler(void* user, const char* section, const char* name,
                            const char* value)
{
    // 如果name为空，可能是新节的开始(当INI_CALL_HANDLER_ON_NEW_SECTION启用时)
    if (!name)
        return 1;
    // 将user指针转换回INIReader对象
    INIReader* reader = static_cast<INIReader*>(user);
    // 创建内部存储键
    string key = MakeKey(section, name);
    // 如果该键已存在(可能是多行值)，用换行符追加
    if (reader->_values[key].size() > 0)
        reader->_values[key] += "\n";
    // 将值添加到键对应的字符串中(value可能为空字符串)
    reader->_values[key] += value ? value : "";
    return 1;  // 返回1继续解析
}
