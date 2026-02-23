# =============================================================================
# live555.cmake - Live555 库 CMake 配置文件
# 
# 本文件负责下载、编译和配置 Live555 多媒体库
# 
# =============================================================================
# Live555 库简介
# =============================================================================
# 
# Live555 是一个开源的 C++ 多媒体流媒体库，提供了丰富的流媒体处理功能。
# 它是一个跨平台的库，支持 Linux、Windows、macOS 等操作系统。
# 官方网站: http://www.live555.com/liveMedia/
# 
# Live555 主要包含以下4个子模块:
# 1. groupsock: 网络套接字封装，处理 UDP/TCP Socket 通信
# 2. liveMedia: 核心媒体流模块，支持 RTP/RTSP 等协议
# 3. UsageEnvironment: 运行环境抽象层，提供任务调度、内存管理等
# 4. BasicUsageEnvironment: 基础运行环境实现
# 
# =============================================================================
# RTSP / RTP / RTCP 协议简介
# =============================================================================
# 
# 这三个协议是流媒体领域最核心的协议，协同工作实现音视频的传输:
# 
# --- RTSP (Real Time Streaming Protocol) ---
# 实时流媒体协议，类似 HTTP 的请求-响应模式
# 用途: 控制流媒体的播放、暂停、停止、seek 等操作
# 特点: 
#   - 是一种"网络遥控器"协议，负责控制流媒体会话
#   - 类似于 HTTP，使用 ASCII 文本格式
#   - 默认端口: 554 (RTSP), 322 (RTSPS 加密)
#   - 方法: OPTIONS, DESCRIBE, SETUP, PLAY, PAUSE, TEARDOWN 等
# 示例 URL: rtsp://192.168.1.100:8554/unicast
# 
# --- RTP (Real-time Transport Protocol) ---
# 实时传输协议，负责传输音视频数据
# 用途: 封装和传输音视频数据
# 特点:
#   - 面向数据报的无连接协议，基于 UDP
#   - 提供时间戳、序列号等机制保证音视频同步
#   - 不保证交付，但延迟低，适合实时传输
#   - 通常配合 RTCP 使用
# 负载类型: H.264 视频通常使用 96，音频 AAC 通常使用 97
# 
# --- RTCP (RTP Control Protocol) ---
# RTP 控制协议，监控 RTP 传输质量
# 用途: 反馈网络状态、质量统计
# 特点:
#   - 周期性地向对端发送统计报告
#   - 包含: 丢包率、抖动、延迟等统计信息
#   - 帮助发送端调整编码码率、接收端检测网络问题
#   - 使用独立的端口（通常是 RTP 端口 + 1）
# 
# --- 协议协作流程 ---
# 1. 客户端通过 RTSP 与服务器建立会话 (DESCRIBE -> SETUP)
# 2. 客户端发送 PLAY 命令开始播放
# 3. 服务器通过 RTP 传输音视频数据给客户端
# 4. 客户端和服务器通过 RTCP 交换质量统计信息
# 5. 客户端可发送 PAUSE/TEARDOWN 控制流媒体
# 
# --- 在本项目中的应用 ---
# RkYoloRtspServer 使用 Live555 实现:
#   - CamRTSPServer: RTSP 服务器，处理客户端连接和控制命令
#   - CamFramedSource: RTP 数据源，提供 H.264 视频帧
#   - CamUnicastServerMediaSubsession: 媒体会话管理
# 
# =============================================================================

# -----------------------------------------------------------------------------
# 第1行: 设置 Live555 库的下载地址
# 
# set(): CMake 设置变量的命令
# LIVE555_URL: 变量名，存储 Live555 库的下载链接
# CACHE STRING: 将变量存入 CMake 缓存，STRING 表示缓存类型为字符串
# http://www.live555.com/liveMedia/public/live555-latest.tar.gz: Live555 官方最新版本下载链接
# -----------------------------------------------------------------------------
set(LIVE555_URL http://www.live555.com/liveMedia/public/live555-latest.tar.gz CACHE STRING "live555 url")

# -----------------------------------------------------------------------------
# 第2行: 设置 Live555 库的编译标志
# 
# Live555 需要一些预处理器定义来适配不同的平台:
# -DBSD=1: 定义 BSD 系统标识，某些 BSD 系统需要
# -DSOCKLEN_T=socklen_t: 定义 socklen_t 类型，确保跨平台兼容性
# -D_FILE_OFFSET_BITS=64: 支持大文件（64位文件偏移），处理大视频文件
# -D_LARGEFILE_SOURCE: 启用大文件支持
# -DALLOW_RTSP_SERVER_PORT_REUSE=1: 允许 RTSP 服务器端口复用（多个 RTSP 服务可用同一端口）
# -DNO_STD_LIB=1: 不使用标准 C++ 库，Live555 有自己的实现
# CACHE STRING: 存入 CMake 缓存
# -----------------------------------------------------------------------------
set(LIVE555_CFLAGS -DBSD=1 -DSOCKLEN_T=socklen_t -D_FILE_OFFSET_BITS=64 -D_LARGEFILE_SOURCE=1 -DALLOW_RTSP_SERVER_PORT_REUSE=1 -DNO_STD_LIB=1 CACHE STRING "live555 CFGLAGS")

# -----------------------------------------------------------------------------
# 第4-6行: 检查是否需要 SSL/TLS 支持（RTSP over SSL）
# 
# OpenSSL 简介:
# - OpenSSL 是一个开源的 SSL/TLS (Secure Sockets Layer / Transport Layer Security) 工具包
# - SSL/TLS 是保障网络通信安全的加密协议
# - 用于在客户端和服务器之间建立加密连接，防止数据被窃听或篡改
# 
# 在流媒体领域:
# - RTSP (Real Time Streaming Protocol): 标准 RTSP 协议，默认端口 554，不加密
# - RTSPS (RTSP over SSL/TLS): 加密的 RTSP，使用 TLS/SSL 加密，默认端口 322
# - 类似于 HTTPS 与 HTTP 的关系，RTSPS 是 RTSP 的安全版本
# 
# if (WITH_SSL): 检查 CMake 是否指定了 WITH_SSL 选项
# find_package(OpenSSL QUIET): 查找系统中的 OpenSSL 库
# QUIET: 静默模式，不输出查找失败的信息
# OpenSSL 用于 RTSPS（安全的 RTSP）连接
# -----------------------------------------------------------------------------
if (WITH_SSL)
  find_package(OpenSSL QUIET)
endif()

# -----------------------------------------------------------------------------
# 第8行: 设置 Live555 源码解压后的目录路径
# 
# CMAKE_BINARY_DIR: CMake 构建目录（build 目录）
# ${CMAKE_BINARY_DIR}/live: 拼接为 build/live 目录
# 例如: /path/to/project/build/live
# -----------------------------------------------------------------------------
set(LIVE ${CMAKE_BINARY_DIR}/live)

# -----------------------------------------------------------------------------
# 第9行: 设置 Live555 头文件目录
# 
# Live555 库包含4个子模块:
# 1. groupsock: 网络套接字封装，处理 UDP/TCP Socket
# 2. liveMedia: 核心媒体流模块，支持 RTP/RTSP 等协议
# 3. UsageEnvironment: 运行环境抽象层
# 4. BasicUsageEnvironment: 基础运行环境实现
# 将这些模块的 include 目录合并到 LIVE555_INC 变量
# -----------------------------------------------------------------------------
set(LIVE555_INC ${LIVE}/groupsock/include ${LIVE}/liveMedia/include ${LIVE}/UsageEnvironment/include ${LIVE}/BasicUsageEnvironment/include)

# -----------------------------------------------------------------------------
# 第10-16行: 下载并解压 Live555 源码
# 
# if (NOT EXISTS ${LIVE}): 如果 Live555 目录不存在，则执行下载
# file (DOWNLOAD ...): 从网络下载 Live555 源码包
# EXECUTE_PROCESS (COMMAND ...): 执行系统命令解压 tar.gz 文件
# ${CMAKE_COMMAND} -E tar xvf: 使用 CMake 的 tar 命令解压
# RESULT_VARIABLE: 保存解压结果到 unpack_result 变量
# if(NOT unpack_result STREQUAL "0"): 如果解压失败（返回值不为0）
# message(FATAL_ERROR ...): 输出致命错误并停止 CMake 配置
# -----------------------------------------------------------------------------
if (NOT EXISTS ${LIVE})
	# 从 Live555 官网下载最新版本的源码包到 build 目录
	file (DOWNLOAD ${LIVE555_URL} ${CMAKE_BINARY_DIR}/live555-latest.tar.gz )
	
	# 解压下载的 tar.gz 文件
	# -x: 解压
	# -v: 显示详细信息
	# -f: 指定文件名
	EXECUTE_PROCESS(COMMAND ${CMAKE_COMMAND} -E tar xvf ${CMAKE_BINARY_DIR}/live555-latest.tar.gz  RESULT_VARIABLE unpack_result)
	
	# 检查解压是否成功
	if(NOT unpack_result STREQUAL "0")
		# 解压失败，输出错误信息并终止构建
		message(FATAL_ERROR "Fetching and compiling live555 failed!")
	endif()
endif()

# -----------------------------------------------------------------------------
# 第17行: 收集 Live555 所有 C/C++ 源文件
# 
# FILE(GLOB ...): 使用通配符收集匹配的文件
# LIVE555_FILES: 变量名，存储所有源文件路径
# ${LIVE}/groupsock/*.c*: groupsock 模块的所有 .c 或 .cpp 文件
# ${LIVE}/liveMedia/*.c*: liveMedia 模块的所有源文件
# ${LIVE}/UsageEnvironment/*.c*: UsageEnvironment 模块源文件
# ${LIVE}/BasicUsageEnvironment/*.c*: BasicUsageEnvironment 模块源文件
# 这些文件将被编译成静态库或直接链接到主程序
# -----------------------------------------------------------------------------
FILE(GLOB LIVE555_FILES ${LIVE}/groupsock/*.c* ${LIVE}/liveMedia/*.c* ${LIVE}/UsageEnvironment/*.c* ${LIVE}/BasicUsageEnvironment/*.c*)

# -----------------------------------------------------------------------------
# 第18行: 收集 Live555 所有头文件
# 
# FILE(GLOB ...): 使用通配符收集匹配的头文件
# LIVE555_INC_FILES: 变量名，存储所有头文件路径
# 用途: 在 CMake 链接时提供头文件路径给编译器
# 类似于第9行的 LIVE555_INC，但这里是动态收集文件列表
# -----------------------------------------------------------------------------
FILE(GLOB LIVE555_INC_FILES ${LIVE}/groupsock/*.h* ${LIVE}/liveMedia/*.h* ${LIVE}/UsageEnvironment/*.h* ${LIVE}/BasicUsageEnvironment/*.h*)

# -----------------------------------------------------------------------------
# 第19-21行: 如果没有找到 OpenSSL，则禁用 SSL 支持
# 
# OpenSSL 的作用:
# - 提供 TLS/SSL 加密功能，用于 RTSPS 安全流媒体传输
# - 如果项目中不需要 RTSPS（加密的 RTSP），可以不需要 OpenSSL
# - 大多数场景下，标准 RTSP (rtsp://) 已经足够，RTSPS (rtsps://) 较少使用
# 
# 如果没有找到 OpenSSL 库:
# - set(...): 在 LIVE555_CFLAGS 标志中添加 -DNO_OPENSSL=1
# 这会禁用 Live555 中的 SSL/TLS 相关代码，避免链接错误
# 因为 Live555 默认可能包含 SSL 相关代码，需要显式禁用
# -----------------------------------------------------------------------------
if (NOT OpenSSL_FOUND)
	# 添加预处理器定义，禁用 OpenSSL 功能
	set(LIVE555_CFLAGS ${LIVE555_CFLAGS} -DNO_OPENSSL=1)
endif()
