/**
 * CamRTSPServer.cc - RTSP 服务器实现文件
 * 
 * =================== 文件功能概述 ===================
 * 
 * 本文件实现了 CamRTSPServer 类，负责创建和管理 RTSP 视频流服务器。
 * 它基于 Live555 开源库构建，提供实时视频流传输服务。
 * 
 * =================== 核心功能 ===================
 * 
 * | 功能 | 说明 |
 * |------|------|
 * | RTSP 服务器创建 | 监听指定端口，提供视频流服务 |
 * | 媒体会话管理 | 为每个摄像头创建独立的媒体会话 |
 * | 视频流复制 | 支持多客户端同时观看同一视频流 |
 * | HTTP 隧道穿透 | 支持 HTTP 方式穿透防火墙 |
 * | RTSP URL 公告 | 客户端可获取视频流地址 |
 * 
 * =================== 数据流程 ===================
 * 
 *     [配置文件 config.ini]
 *             │
 *             ▼
 *     [读取服务器配置]
 *             │
 *             ▼
 *     [创建 Live555 环境]
 *             │
 *             ├──────────────────────────────────────┐
 *             ▼                                      ▼
 *     [RTSP 服务器创建]                    [HTTP 隧道设置（可选）]
 *             │                                      │
 *             ▼                                      │
 *     [添加媒体会话] ◄───────────────────────────────┘
 *             │
 *             ├─> [创建 CamFramedSource（视频源）]
 *             │
 *             ├─> [创建 StreamReplicator（流复制器）]
 *             │
 *             ├─> [创建 ServerMediaSession（媒体会话）]
 *             │
 *             ├─> [添加单播子会话]
 *             │
 *             └─> [公告 RTSP URL]
 *                     │
 *                     ▼
 *             [进入事件循环，等待客户端连接]
 * 
 * =================== 主要类成员 ===================
 * 
 * | 成员变量 | 类型 | 说明 |
 * |---------|------|------|
 * | scheduler_ | BasicTaskScheduler* | Live555 任务调度器 |
 * | env_ | BasicUsageEnvironment* | Live255 运行环境 |
 * | server_ | RTSPServer* | RTSP 服务器对象 |
 * | transcoders_ | vector<shared_ptr<TransCoder>> | 视频转码器列表 |
 * | allocatedVideoSources | vector<CamFramedSource*> | 已分配的视频源列表 |
 * | config | Config_t | 服务器配置参数 |
 * | watcher_ | int | 事件循环控制标志 |
 * 
 * =================== 关键函数 ===================
 * 
 * | 函数 | 功能 | 调用时机 |
 * |------|------|--------|
 * | CamRTSPServer() | 构造函数，初始化配置和 Live555 环境 | 对象创建时 |
 * | ~CamRTSPServer() | 析构函数，释放所有资源 | 对象销毁时 |
 * | run() | 启动服务器并进入事件循环 | 服务器启动时 |
 * | stopServer() | 停止服务器 | 收到停止信号时 |
 * | addTranscoder() | 添加视频转码器 | 添加新摄像头时 |
 * | addMediaSession() | 创建媒体会话 | 服务器运行时 |
 * | announceStream() | 公告视频流 URL | 媒体会话创建后 |
 * 
 * =================== 依赖库 ===================
 * 
 * | 库 | 用途 |
 * |---|------|
 * | Live555 | RTSP 服务器核心实现 |
 * | INIReader | 配置文件读取 |
 * | log | 日志记录功能 |
 * 
 * =================== 使用示例 ===================
 * 
 * // 创建 RTSP 服务器实例（主程序中）
 * CamRTSPServer server;
 * 
 * // 添加视频转码器（每个摄像头一个）
 * server.addTranscoder(transcoder);
 * 
 * // 启动服务器（阻塞运行）
 * server.run();
 * 
 * =================== 注意事项 ===================
 * 
 * 1. 需要在 Linux 环境下运行，不支持 Windows
 * 2. 需要 root 权限访问摄像头设备
 * 3. RTSP 默认端口 8554，可通过配置文件修改
 * 4. 支持 HTTP 隧道穿透防火墙（可选）
 * 
 */

#include "CamRTSPServer.h"  // 引入 CamRTSPServer 类的头文件，声明了 RTSP 服务器的接口
#include "INIReader.h"        // 引入 INI 配置文件读取器的头文件，用于读取服务器配置
#include "log.h"              // 引入日志记录功能的头文件，用于输出运行日志

// CamRTSPServer 类的构造函数
// 初始化成员变量：watcher_(0) 用于事件循环控制，scheduler_(nullptr) 和 env_(nullptr) 用于 Live555 环境
CamRTSPServer::CamRTSPServer() :
    watcher_(0),              // watcher_ 用于控制事件循环的退出，0 表示正常运行
    scheduler_(nullptr),      // scheduler_ 是任务调度器指针，初始化为 nullptr，稍后创建
    env_(nullptr)            // env_ 是 Live555 的运行环境指针，初始化为 nullptr
{
    // 读取配置文件 config.ini，创建 INIReader 实例
    INIReader configs("./configs/config.ini");
    
    // 检查配置文件是否成功读取
    // ParseError() 返回 0 表示解析成功，负数表示失败
    if (configs.ParseError() < 0) {
        // 配置文件读取失败，记录错误日志
        LOG(ERROR, "read server config failed.");
        // 直接返回，避免使用未初始化的配置
        return;
    } else {
        // 配置文件读取成功，从配置文件中读取各项参数
        
        // 读取 RTSP 服务器端口号，默认值为 8554
        // 配置项格式：[server] rtsp_port = 8554
        config.rtspPort = configs.GetInteger("server", "rtsp_port", 8554);
        
        // 读取流名称，用于 RTSP URL 的一部分，默认值为 "unicast"
        // 完整 RTSP URL 格式：rtsp://IP:PORT/stream_name
        config.streamName = configs.Get("server", "stream_name", "unicast");
        
        // 读取输出数据包缓冲区的最大大小，默认值为 2000000 字节（约 2MB）
        // 用于 RTP 发送视频数据时的缓冲区
        config.maxBufSize = configs.GetInteger("server", "max_buf_size", 2000000);
        
        // 读取单个 RTP 数据包的最大大小，默认值为 1500 字节
        // 这个值通常与 MTU（最大传输单元）保持一致，避免 IP 分片
        config.maxPacketSize = configs.GetInteger("server", "max_packet_size", 1500);
        
        // 读取是否启用 HTTP 隧道，默认值为 false
        // HTTP 隧道用于在防火墙环境下穿透 RTSP
        config.isHttpEnable = configs.GetBoolean("server", "http_ebable", false);
        
        // 读取 HTTP 隧道端口号，默认值为 8000
        // 仅当 isHttpEnable 为 true 时生效
        config.httpPort = configs.GetInteger("server", "http_port", 8000);
        
        // 读取视频码率，单位为 kbps（千比特每秒），默认值为 2000
        // 用于 H.264 编码时的码率控制
        config.bitrate = configs.GetInteger("server", "bitrate", 2000);
    }

    // 设置 Live555 输出数据包缓冲区的最大大小
    // OutPacketBuffer 是 Live555 库中用于存储待发送 RTP 数据的缓冲区类
    // maxSize 是静态成员变量，设置后对所有 RTP 数据包生效
    OutPacketBuffer::maxSize = config.maxBufSize;
    
    // 记录日志，显示输出缓冲区大小配置
    LOG(NOTICE, "setting OutPacketbuffer max size to %d (bytes)", OutPacketBuffer::maxSize);

    // 创建 Live555 的任务调度器
    // BasicTaskScheduler 是 Live555 中最常用的任务调度器实现
    // 它负责管理所有定时任务和 I/O 事件
    scheduler_ = BasicTaskScheduler::createNew();
    
    // 创建 Live555 的运行环境
    // BasicUsageEnvironment 是 Live555 中用于输出日志和错误的运行环境
    // 它需要与 scheduler_ 配合使用
    env_ = BasicUsageEnvironment::createNew(*scheduler_);
}

// CamRTSPServer 类的析构函数
// 用于释放服务器运行过程中分配的资源
CamRTSPServer::~CamRTSPServer()
{
    // 关闭 RTSP 服务器
    // Medium::close() 是 Live555 中用于关闭媒体对象的通用函数
    // 会自动释放相关资源
    Medium::close(server_);

    // 遍历并关闭所有已分配的视频源
    // allocatedVideoSources 存储了在运行过程中创建的 CamFramedSource 对象
    for (auto &src : allocatedVideoSources) {
        if (src)
            // 关闭每个视频源，释放其占用的资源
            Medium::close(src);
    }

    // 回收 Live555 运行环境占用的资源
    // 这是一个重要的清理步骤，避免内存泄漏
    env_->reclaim();
    
    // 释放任务调度器
    // 只有在 scheduler_ 不为 nullptr 时才需要删除
    if (scheduler_)
        // delete 是 C++ 中释放堆内存的关键字
        // 释放 scheduler_ 指向的 BasicTaskScheduler 对象
        delete scheduler_;

    // 清空转码器列表
    // transcoders_ 是 shared_ptr 列表，清空后引用计数减 1
    transcoders_.clear();
    
    // 清空已分配的视频源列表
    // 清空后列表大小变为 0，所有元素被释放
    allocatedVideoSources.clear();
    
    // 将 watcher_ 重置为 0
    watcher_ = 0;

    // 记录日志，显示服务器已被销毁
    LOG(NOTICE, "RTSP server has been destructed!");
}

// 停止 RTSP 服务器的函数
// 通过设置 watcher_ 变量来通知事件循环退出
void CamRTSPServer::stopServer()
{
    // 记录日志，显示停止函数已被调用
    LOG(NOTICE, "Stop server is involed!");
    
    // 设置 watcher_ 为 's'（stop 的缩写）
    // 在事件循环中会检查这个值，当其为非 0 时退出循环
    watcher_ = 's';
}

// 运行 RTSP 服务器的主函数
// 这个函数会启动服务器并进入事件循环，一直阻塞直到服务器关闭
//
// =================== run() 函数详细说明 ===================
//
// 本函数是 RTSP 服务器的启动入口，完成了以下工作：
//
// 步骤1：创建 RTSP 服务器
//   - 调用 RTSPServer::createNew() 在指定端口创建服务器
//   - 端口号从配置文件读取，默认 8554
//   - 如果创建失败，记录错误日志并退出程序
//
// 步骤2：配置 HTTP 隧道（可选）
//   - 如果配置文件中启用了 HTTP 隧道
//   - 调用 setUpTunnelingOverHTTP() 设置 HTTP 隧道
//   - 用于在防火墙环境下穿透 RTSP
//
// 步骤3：创建媒体会话
//   - 遍历所有已添加的转码器（transcoders_）
//   - 为每个转码器调用 addMediaSession() 创建媒体会话
//   - 包括：视频源、流复制器、子会话等
//
// 步骤4：进入事件循环
//   - 调用 doEventLoop() 启动 Live555 事件循环
//   - 这是一个【阻塞函数】，调用后程序会停在这里等待事件
//   - "阻塞" 的意思是：
//     * 函数不会立即返回，它会一直等待
//     * 直到有事件发生（如客户端连接、收到数据、超时等）
//     * 或者收到停止信号（watcher_ 被设置为非 0 值）
//   - 阻塞期间，函数内部在循环处理各种事件，不会消耗 CPU 空转
//   - 事件循环负责：
//     * 监听 RTSP 端口（8554），等待客户端连接
//     * 处理客户端的 RTSP 请求（DESCRIBE、SETUP、PLAY、PAUSE、TEARDOWN）
//     * 通过 RTP 协议发送视频数据给客户端
//     * 处理各种网络事件和定时任务
//
// 退出条件：
//   - 当 stopServer() 被调用时，会设置 watcher_ = 's'
//   - 事件循环检测到 watcher_ 不为 0 时退出
//
// 注意事项：
//   - 这是一个阻塞函数，调用后不会返回
//   - 如果需要停止服务器，必须从另一个线程调用 stopServer()
//   - 服务器停止后，doEventLoop() 才会返回
//
void CamRTSPServer::run()
{
    // 在指定的 RTSP 端口上创建 RTSP 服务器
    // RTSPServer::createNew() 是 Live555 库中创建 RTSP 服务器的函数
    // 第一个参数是 Live555 运行环境，第二个参数是端口号
    // createNew() 返回一个指向 RTSPServer 对象的指针，如果失败返回 nullptr
    server_ = RTSPServer::createNew(*env_, config.rtspPort);
    
    // 检查服务器是否创建成功
    if (!server_) {
        // 服务器创建失败，记录错误日志
        // env_->getResultMsg() 获取最近一次错误的详细信息
        LOG(ERROR, "Failed to create RTSP server: %s", env_->getResultMsg());
        // 退出程序，返回错误码 1
        exit(1);
    }

    // 记录日志，显示服务器已成功创建以及监听的端口号
    LOG(NOTICE, "Server has been created on port %d", config.rtspPort);

    // 检查是否启用了 HTTP 隧道
    // HTTP 隧道允许 RTSP 数据通过 HTTP 端口传输，用于穿透防火墙
    if (config.isHttpEnable) {
        // 设置 HTTP 隧道，参数为 HTTP 端口号
        // setUpTunnelingOverHTTP() 返回 true 表示设置成功
        auto ret = server_->setUpTunnelingOverHTTP(config.httpPort);
        if (ret) {
            // HTTP 隧道设置成功，记录日志
            LOG(NOTICE, "Enable HTTP tunneling over:%d", config.httpPort);
        }
    }

    // 记录日志，表示正在为每个转码器创建媒体会话
    LOG(INFO, "Creating media session for each transcoder");
    
    // 遍历所有已添加的转码器
    // transcoders_ 存储了所有的 TransCoder（视频转码器）对象
    for (auto &transcoder : transcoders_) {
        // 为每个转码器添加一个媒体会话
        // 参数：转码器对象、流名称、流描述
        addMediaSession(transcoder, config.streamName.c_str(), "stream description");
    }

    // 启动 Live555 的事件循环
    // doEventLoop() 是一个阻塞函数，会一直运行直到收到停止信号
    // &watcher_ 是事件循环的退出标志，当 watcher_ 被设置为非 0 值时循环退出
    env_->taskScheduler().doEventLoop(&watcher_); // do not return;  // 注意：这个函数不会返回，除非服务器被停止
}

// 宣布（公告）视频流的函数
// 在客户端成功连接后调用，输出视频流的 URL 供客户端播放
void CamRTSPServer::announceStream(ServerMediaSession *sms, const std::string &deviceName)
{
    // 获取 RTSP URL
    // rtspURL() 函数返回 RTSP 服务器为指定媒体会话生成的完整 URL
    // 返回值是一个动态分配的字符数组，需要手动释放
    auto url = server_->rtspURL(sms);
    
    // 记录日志，显示设备名称和对应的 RTSP URL
    // 客户端可以使用这个 URL 通过 VLC 等播放器观看视频流
    LOG(NOTICE, "Play the stream of the %s, url: %s", deviceName.c_str(), url);
    
    // 释放 rtspURL() 返回的动态内存
    // url 是 new[] 分配的字符数组，需要用 delete[] 释放
    delete[] url;
}

// 添加媒体会话的函数
// 为指定的转码器创建一个完整的媒体会话，包括视频源、复制器和子会话
void CamRTSPServer::addMediaSession(std::shared_ptr<TransCoder> transoder, const std::string &streamName,
                                    const std::string &streamDesc)
{
    // 记录日志，显示正在为哪个摄像头添加媒体会话
    // transoder->getConfig().device_name 获取转码器关联的摄像头设备名称（如 /dev/video0）
    LOG(INFO, "Adding media session for camera: %s", transoder->getConfig().device_name.c_str());

    // 创建自定义的视频帧源对象
    // CamFramedSource 是继承自 Live555 的 FramedSource 的自定义类
    // 用于从 TransCoder 获取编码后的视频帧数据
    // 参数：Live555 运行环境、转码器对象
    auto framedSource = CamFramedSource::createNew(*env_, *transoder);

    // 将创建的视频源保存到列表中，以便在析构函数中释放
    // 这样可以确保服务器关闭时正确释放所有资源
    // push_back() 是 C++ STL 中 vector 容器的成员函数
    // 作用：将元素添加到容器的末尾
    // 语法：container.push_back(element)
    // 示例：如果 vector 有 [A, B]，push_back(C) 后变成 [A, B, C]
    // 注意：
    //   - push_back 会拷贝或移动元素到容器中
    //   - 对于指针，拷贝的是指针值，不是对象本身
    //   - emplace_back() 是 C++11 引入的更高效版本，直接在容器中构造对象
    allocatedVideoSources.push_back(framedSource);

    // 创建流复制器
    // StreamReplicator 允许一个视频源被多个客户端共享
    // 当有多个客户端同时观看同一视频流时，只需要一个视频源实例
    // 参数：Live555 运行环境、视频源对象、False 表示不复制视频源本身
    //
    // auto 是 C++11 引入的关键字，用于自动类型推导
    // 编译器会根据右侧的初始化表达式自动推断变量的类型
    // 例如：auto x = 10; 编译器会推断 x 的类型为 int
    // 优点：简化代码书写，尤其适合长类型名
    // 缺点：降低代码可读性，不熟悉类型的人不知道变量类型
    auto replicator = StreamReplicator::createNew(*env_, framedSource, False);

    // 创建服务器媒体会话
    // ServerMediaSession 代表一个完整的媒体会话（一个视频流）
    // 参数：运行环境、流名称、流描述、是否共享、SDP 信息
    // 这里的 SDP 信息 "a=fmtp:96\n" 指定了 RTP 负载类型为 96（H.264）
    //
    // auto 关键字：让编译器自动推断变量的实际类型
    // 这里的 auto 推断为 ServerMediaSession* 类型
    // 完整类型是：ServerMediaSession* sms = ServerMediaSession::createNew(...)
    auto sms = ServerMediaSession::createNew(*env_, streamName.c_str(), "stream information",
                                             streamDesc.c_str(), False, "a=fmtp:96\n");

    // 创建单播媒体子会话并添加到媒体会话中
    // CamUbicastServerMediaSubsession 是自定义的单播子会话类
    // 参数：运行环境、流复制器、视频码率、最大数据包大小
    // 这个子会话负责处理单个客户端的视频流传输
    sms->addSubsession(CamUbicastServerMediaSubsession::createNew(*env_, replicator, config.bitrate, config.maxPacketSize));

    // 将媒体会话添加到 RTSP 服务器
    // 添加后，客户端可以通过 RTSP URL 访问这个视频流
    //
    // -> 是 C++ 的"箭头运算符"（成员访问运算符）
    // 作用：通过指针访问对象的成员
    // 语法：pointer->member 等价于 (*pointer).member
    // 示例：
    //   server_ 是 RTSPServer* 类型的指针
    //   server_->addServerMediaSession(sms) 
    //   等价于 (*server_).addServerMediaSession(sms)
    // 为什么不直接用 . 运算符？
    //   因为 server_ 是指针（指向 RTSPServer 对象的内存地址）
    //   指针变量存储的是内存地址，需要用 -> 访问成员
    server_->addServerMediaSession(sms);

    // 公告视频流，输出 RTSP URL 供客户端使用
    // 同时传入设备名称用于日志显示
    announceStream(sms, transoder->getConfig().device_name);
}

// 添加转码器的函数
// 将一个视频转码器添加到服务器中，后续会为其创建媒体会话
void CamRTSPServer::addTranscoder(std::shared_ptr<TransCoder> transcoder)
{
    // 将转码器添加到列表中
    // emplace_back() 是 C++11 引入的函数，直接在列表末尾构造元素
    // 比 push_back() 更高效，因为它不需要额外的复制或移动操作
    transcoders_.emplace_back(transcoder);
}
