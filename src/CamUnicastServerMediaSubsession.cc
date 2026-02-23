/**
 * CamUnicastServerMediaSubsession.cc - 单播媒体子会话实现文件
 * 
 * =================== 单播（Unicast）解释 ===================
 * 
 * 单播（Unicast）是指一对一的数据传输模式：
 *   - 一个发送端对应一个接收端
 *   - 视频流从服务器发送到单个客户端
 *   - 每个客户端需要独立的连接
 * 
 * 对比：
 * 
 * | 传输模式 | 发送端数量 | 接收端数量 | 适用场景 |
 * |----------|------------|------------|----------|
 * | 单播 | 1 | 1 | 一对一监控 |
 * | 组播 | 1 | 多 | 电视直播 |
 * | 广播 | 1 | 所有 | 局域网发现 |
 * 
 * 本项目使用单播，因为：
 *   - RTSP 服务器为每个客户端创建独立的会话
 *   - 每个客户端可以独立控制播放/暂停
 *   - 适合监控摄像头这种一对一场景
 * 
 * 媒体子会话（Media Subsession）：
 *   - 一个完整的视频流会话可能包含多个子会话
 *   - 例如：视频轨 + 音频轨
 *   - 每个子会话处理一种媒体类型
 *   - 本项目只处理视频（H.264）
 *
 * 
 * =================== 文件功能概述 ===================
 * 
 * 本文件实现了 CamUbicastServerMediaSubsession 类的所有方法，
 * 负责处理单播视频流的创建、传输和客户端管理。
 * 
 * =================== 实现要点 ===================
 * 
 * | 功能 | 实现位置 |
 * |------|----------|
 * | 创建媒体子会话 | createNew() |
 * | 构造函数 | CamUbicastServerMediaSubsession() |
 * | 创建视频源 | createNewStreamSource() |
 * | 创建 RTP 发送器 | createNewRTPSink() |
 * | 获取流参数 | getStreamParameters() |
 * | 删除流 | deleteStream() |
 * 
 * =================== 数据流程 ===================
 * 
 * 客户端连接流程：
 * 
 *     [SETUP 请求]
 *           │
 *           ▼
 *     [getStreamParameters()]
 *           │ 记录客户端 IP
 *           ▼
 *     [createNewStreamSource()] ──> 创建 H264VideoStreamDiscreteFramer
 *           │
 *           ▼
 *     [createNewRTPSink()] ──────> 创建 H264VideoRTPSink
 *           │
 *           ▼
 *     [PLAY 请求]
 *           │
 *           ▼
 *     [RTP 数据发送]
 * 
 * 客户端断开流程：
 * 
 *     [TEARDOWN 请求]
 *           │
 *           ▼
 *     [deleteStream()]
 *           │ 移除客户端 IP 记录
 *           ▼
 *     [资源清理]
 * 
 */

#include "CamUnicastServerMediaSubsession.h"  // 引入头文件，声明类接口
#include "log.h"  // 引入日志头文件，用于输出运行日志

// =================== createNew 工厂方法实现 ===================

/**
 * createNew 静态工厂方法
 * 
 * 创建 CamUbicastServerMediaSubsession 实例
 * 这是一个静态方法，不需要先创建对象就能调用
 * 
 * 实现逻辑：
 *   - 使用 new 关键字在堆上分配内存
 *   - 调用构造函数初始化对象
 *   - 返回指向新对象的指针
 * 
 * 参数 env Live555 运行环境引用
 * 参数 replicator 流复制器指针
 * 参数 estBitrate 预估码率（kbps），用于控制视频质量和带宽
 *   - kbps = 千比特每秒
 *   - 2000 kbps = 2 Mbps
 *   - 码率越高，视频越清晰，占用带宽越大
 *   - 本项目默认 2000 kbps（2 Mbps）
 *
 *   =================== 码率（Bitrate）详解 ===================
 *
 *   码率是视频编码中最重要的参数之一，表示每秒传输的数据量：
 *   - 单位：kbps（千比特每秒）或 Mbps（兆比特每秒）
 *   - 1 Mbps = 1000 kbps
 *   - 码率直接影响视频质量和网络带宽需求
 *
 *   码率与视频质量的关系：
 *   - 码率越高：视频越清晰、细节越多，但需要更大带宽
 *   - 码率越低：视频越模糊、细节丢失，但节省带宽
 *
 *   码率与分辨率的关系：
 *   - 分辨率越高，需要的码率越高才能保持相同画质
 *   - 低分辨率可以用较低码率达到较好效果
 *
 *   实际应用中的考虑：
 *   - 网络带宽：码率不能超过可用带宽，建议预留 20% 余量
 *   - 存储空间：高码率视频会占用更多磁盘空间
 *   - 设备性能：解码高码率视频需要更强处理能力
 *
 *   2000 kbps 对应的分辨率取决于编码效率：
 *   - H.264 编码下大致对应关系：
 *   
 *   | 分辨率 | 码率 | 适用场景 |
 *   |--------|------|----------|
 *   | 320×240 | 500 kbps | 很低带宽 |
 *   | 640×480 | 1000 kbps | 标清监控 |
 *   | 1280×720 | 2000-3000 kbps | 高清监控 |
 *   | 1920×1080 | 4000-8000 kbps | 全高清监控 |
 *   
 *   - 本项目使用 640×480 分辨率 + 2000 kbps 码率
 *   - 属于标清偏高画质，网络带宽需求适中
 * 参数 udpDatagramSize UDP 数据包大小
 * 返回值 返回新创建的实例指针
 */

// =================== 函数声明解析 ===================
//
// CamUbicastServerMediaSubsession *  <- 返回类型：指向该类的指针
//   - 使用 * 表示返回指针类型，而不是对象本身
//   - 调用者需要用指针接收（CamUbicastServerMediaSubsession *ptr）
//
// CamUbicastServerMediaSubsession::createNew  <- 函数名
//   - :: 是作用域解析运算符
//   - 表示 createNew 是 CamUbicastServerMediaSubsession 类的成员函数
//   - createNew 是静态工厂方法，用于创建对象实例
//
// (UsageEnvironment &env,                    <- 参数1：Live555 运行环境引用
//  StreamReplicator *replicator,             <- 参数2：流复制器指针
//  size_t estBitrate,                        <- 参数3：预估码率
//  size_t udpDatagramSize)                   <- 参数4：UDP 数据包大小
//
// =================== 具体实现 ===================
CamUbicastServerMediaSubsession *
CamUbicastServerMediaSubsession::createNew(UsageEnvironment &env,
                                           StreamReplicator *replicator,
                                           size_t estBitrate, size_t udpDatagramSize)
{
    // 使用 new 创建对象并返回指针
    // 类似于：CamUbicastServerMediaSubsession obj(...); return &obj;
    // 但 new 是在堆上分配内存，不会随函数结束释放
    return new CamUbicastServerMediaSubsession(env, replicator, estBitrate, udpDatagramSize);
}

// =================== 构造函数实现 ===================

/**
 * CamUbicastServerMediaSubsession 受保护构造函数
 *
 * 初始化成员变量，打印创建日志
 *
 * =================== 构造函数详细解释 ===================
 *
 * 构造函数是类的一种特殊成员函数：
 *   - 与类名相同
 *   - 没有返回类型
 *   - 在创建对象时自动调用
 *   - 用于初始化对象的成员变量
 *
 * 本类的构造函数特点：
 *   - 受保护（protected）访问级别
 *   - 只能通过 createNew() 工厂方法创建
 *   - 不能直接用 new 创建
 *
 * 初始化列表说明：
 *   - 格式：成员变量(参数值)
 *   - 比在函数体中赋值更高效
 *   - 对于引用成员和 const 成员必须使用
 *
 * 参数 env Live555 运行环境引用
 * 参数 replicator 流复制器指针
 * 参数 estBitrate 预估码率
 * 参数 udpDatagramSize UDP 数据包大小
 */
CamUbicastServerMediaSubsession::CamUbicastServerMediaSubsession(UsageEnvironment &env,
                                                                 StreamReplicator *replicator,
                                                                 size_t estBitrate,
                                                                 size_t udpDatagramSize) :
    // 调用基类的构造函数
    // 参数：运行环境，是否共享
    OnDemandServerMediaSubsession(env, False),
    // 初始化成员变量列表
    // 格式：成员变量(参数值)
    replicator_(replicator),         // 初始化流复制器指针
    estBitrate_(estBitrate),         // 初始化预估码率
    udpDatagramSize_(udpDatagramSize)  // 初始化 UDP 数据包大小
{
    // 记录日志，显示子会话已创建
    // 显示 UDP 数据包大小和预估码率
    LOG(INFO, "Unicast media subsession with UDP datagram size of %d\n"
              "\tand estimated bitrate of %d (kbps) is created",
        udpDatagramSize, estBitrate);
}

// =================== createNewStreamSource 实现 ===================

/**
 * 创建新的视频流源
 * 
 * 当客户端发起 SETUP 请求时调用此方法
 * 使用流复制器创建可共享的视频源，并包装为 H.264 帧组装器
 * 
 * 参数 clientSessionId 客户端会话 ID，用于标识不同客户端
 * 参数 estBitrate 输出参数，实际码率估计值
 * 返回值 返回创建的视频源指针
 * 
 * 实现步骤：
 *   1. 设置预估码率
 *   2. 从流复制器创建视频源副本
 *   3. 包装为 H264VideoStreamDiscreteFramer
 */
FramedSource *
CamUbicastServerMediaSubsession::createNewStreamSource(unsigned clientSessionId, unsigned &estBitrate)
{
    // 设置预估码率
    // static_cast 是 C++ 的类型转换运算符
    // 将 size_t 转换为 unsigned int
    estBitrate = static_cast<unsigned int>(this->estBitrate_);
    // this-> 表示类的成员变量，避免命名冲突

    // 从流复制器创建视频源副本
    // createStreamReplica() 创建一个共享的视频源
    // 多个客户端可以共享同一个视频源，节省资源
    auto source = replicator_->createStreamReplica();

    // 创建 H.264 视频帧组装器
    // H264VideoStreamDiscreteFramer 负责：
    //   - 处理 H.264 NAL 单元
    //   - 添加时间戳
    //   - 组装 RTP 包
    // 参数：运行环境、视频源
    // only discrete frames are being sent (w/o start code bytes)
    // 注释：只发送离散帧，不包含起始码字节
    return H264VideoStreamDiscreteFramer::createNew(envir(), source);
}

// =================== createNewRTPSink 实现 ===================

/**
 * 创建新的 RTP 发送器
 * 
 * 创建 H.264 视频 RTP 发送器，并设置数据包大小
 * 
 * 参数 rtpGroupsock RTP 组播/单播套接字
 * 参数 rtpPayloadTypeIfDynamic RTP 负载类型（96 表示 H.264）
 * 参数 inputSource 输入视频源
 * 返回值 返回创建的 RTP 发送器指针
 * 
 * 实现步骤：
 *   1. 创建 H264VideoRTPSink
 *   2. 设置 RTP 包大小
 *   3. 返回发送器指针
 */
RTPSink *
CamUbicastServerMediaSubsession::createNewRTPSink(Groupsock *rtpGroupsock,
                                                  unsigned char rtpPayloadTypeIfDynamic,
                                                  FramedSource *inputSource)
{
    // 创建 H.264 视频 RTP 发送器
    // H264VideoRTPSink 负责将 H.264 数据封装为 RTP 包并发送
    // 参数：运行环境、套接字、负载类型
    auto sink = H264VideoRTPSink::createNew(envir(), rtpGroupsock, rtpPayloadTypeIfDynamic);
    
    // 设置 RTP 数据包的大小
    // setPacketSizes() 设置 RTP 包的最大和最小大小
    // 参数1：最小包大小
    // 参数2：最大包大小
    // 这里设置为 udpDatagramSize_（通常为 1500 字节）
    sink->setPacketSizes(static_cast<unsigned int>(udpDatagramSize_), static_cast<unsigned int>(udpDatagramSize_));
    
    // 返回创建的 RTP 发送器
    return sink;
}

// =================== getStreamParameters 实现 ===================

/**
 * 获取流参数
 * 
 * 当客户端发起 SETUP 请求时调用
 * 记录客户端 IP 地址，并调用基类方法设置传输参数
 * 
 * 参数 clientSessionId 客户端会话 ID
 * 参数 clientAddress 客户端地址结构体
 * 参数 clientRTPPort 客户端 RTP 端口
 * 参数 clientRTCPPort 客户端 RTCP 端口
 * 参数 tcpSocketNum TCP 套接字编号（用于 TCP 传输）
 * 参数 rtpChannelId RTP 通道 ID
 * 参数 rtcpChannelId RTCP 通道 ID
 * 参数 tlsState TLS 状态
 * 参数 destinationAddress 目标地址（输出）
 * 参数 destinationTTL 生存时间（输出）
 * 参数 isMulticast 是否组播（输出）
 * 参数 serverRTPPort 服务器 RTP 端口（输出）
 * 参数 serverRTCPPort 服务器 RTCP 端口（输出）
 * 参数 streamToken 流令牌（输出）
 */

// =================== 函数声明解析 ===================
//
// void  <- 返回类型：无返回值
//   - 这个函数不返回任何值
//   - 它执行一些操作后直接结束
//
// CamUbicastServerMediaSubsession::getStreamParameters  <- 函数名
//   - :: 是作用域解析运算符
//   - 表示 getStreamParameters 是 CamUbicastServerMediaSubsession 类的成员函数
//   - 此函数用于获取流传输参数
//
// 参数列表（共13个参数）：
//
// unsigned clientSessionId                                    [参数1]
//   - 类型：unsigned（无符号整型）
//   - 含义：客户端会话 ID，用于标识唯一的客户端连接
//   - 类似：每个客户端有一个唯一的编号
//
// struct sockaddr_storage const &clientAddress               [参数2]
//   - 类型：struct sockaddr_storage const &（常量引用）
//   - 含义：客户端的网络地址结构体
//   - const 表示函数内不会修改这个地址
//   - & 表示引用传递，避免拷贝
//   - sockaddr_storage 可以存 IPv4 或 IPv6 地址
//
// Port const &clientRTPPort                                 [参数3]
//   - 类型：Port const &（常量引用）
//   - 含义：客户端的 RTP 端口号
//   - RTP 用于传输视频数据
//
// Port const &clientRTCPPort                                [参数4]
//   - 类型：Port const &（常量引用）
//   - 含义：客户端的 RTCP 端口号
//   - RTCP 用于传输控制信息（如丢包率）
//
// int tcpSocketNum                                           [参数5]
//   - 类型：int
//   - 含义：TCP 套接字编号
//   - 如果使用 TCP 传输视频，这个是套接字描述符
//   - 如果使用 UDP 传输，这个值为 -1
//
// unsigned char rtpChannelId                                 [参数6]
//   - 类型：unsigned char（0-255 的整数）
//   - 含义：RTP 通道 ID
//   - 用于 RTSP 协议中区分音视频流
//
// unsigned char rtcpChannelId                               [参数7]
//   - 类型：unsigned char
//   - 含义：RTCP 通道 ID
//
// TLSState *tlsState                                        [参数8]
//   - 类型：指针
//   - 含义：TLS 加密状态
//   - 如果不使用加密，值为 nullptr
//
// struct sockaddr_storage &destinationAddress               [参数9]
//   - 类型：引用（非 const，可以修改）
//   - 含义：目标地址（输出参数）
//   - 函数内部会设置这个值为服务器的目标地址
//
// u_int8_t &destinationTTL                                 [参数10]
//   - 类型：引用
//   - 含义：生存时间（Time To Live）
//   - 控制数据包在网络中的最大跳数
//
// Boolean &isMulticast                                      [参数11]
//   - 类型：引用
//   - 含义：是否使用组播（输出参数）
//   - 本项目固定为 False（单播）
//
// Port &serverRTPPort                                      [参数12]
//   - 类型：引用
//   - 含义：服务器分配的 RTP 端口（输出参数）
//   - 函数内部会分配一个端口给服务器
//
// Port &serverRTCPPort                                     [参数13]
//   - 类型：引用
//   - 含义：服务器分配的 RTCP 端口（输出参数）
//
// void *&streamToken                                        [参数14]
//   - 类型：void 指针的引用
//   - 含义：流令牌，用于标识这个流
//   - 可以理解为流的"身份证"
//   - 函数内部会创建一个令牌返回给调用者
//
// =================== 函数功能总结 ===================
//
// 这个函数的主要作用：
//   1. 提取客户端的 IP 地址
//   2. 将客户端信息保存到映射表中
//   3. 调用基类方法设置传输参数
//
void CamUbicastServerMediaSubsession::getStreamParameters(unsigned clientSessionId,
                                                          struct sockaddr_storage const &clientAddress,
                                                          Port const &clientRTPPort,
                                                          Port const &clientRTCPPort,
                                                          int tcpSocketNum,
                                                          unsigned char rtpChannelId,
                                                          unsigned char rtcpChannelId,
                                                          TLSState *tlsState,
                                                          struct sockaddr_storage &destinationAddress,
                                                          u_int8_t &destinationTTL,
                                                          Boolean &isMulticast,
                                                          Port &serverRTPPort,
                                                          Port &serverRTCPPort,
                                                          void *&streamToken)
{
    // =================== 代码解析 ===================
    //
    // char ipStr[INET6_ADDRSTRLEN] = {0};  <- 第412行
    //
    // 这一行的含义：
    //
    // 1. char
    //    - 类型：字符类型
    //    - 用于存储单个字符
    //    - 在这里用于存储 IP 地址字符串
    //
    // 2. ipStr
    //    - 变量名：ip string（IP 字符串的缩写）
    //    - 这是一个数组名，用于存放 IP 地址
    //
    // 3. [INET6_ADDRSTRLEN]
    //    - 数组大小：INET6_ADDRSTRLEN 是一个宏
    //    - 定义在 <arpa/inet.h> 或 <WS2tcpip.h> 中
    //    - 值为 46（IPv6 地址的最大长度）
    //    - IPv4 地址最长 15 字符（如 "192.168.1.1"）
    //    - IPv6 地址最长 45 字符
    //    - 预留 46 字节足够存放任何 IP 地址
    //
    // 4. = {0}
    //    - 初始化：把所有字节设为 0
    //    - 这是数组初始化语法
    //    - 等价于：char ipStr[46] = {0}; 或 char ipStr[46] = {};
    //    - 目的：确保字符串以空字符结尾，避免乱码
    //
    // 为什么需要这个变量？
    //    - sockaddr_storage 存放的是二进制格式的 IP 地址
    //    - 如 IPv4 地址：192.168.1.1 实际存为 C0 A8 01 01（十六进制）
    //    - 我们需要转换成可读字符串格式才能显示和记录
    //    - ipStr 就是用来存放转换后的字符串
    //
    // 典型值示例：
    //    - IPv4: "192.168.1.100" (16 字符)
    //    - IPv6: "2001:0db8:85a3:0000:0000:8a2e:0370:7334" (45 字符)
    //
    // 用于存储客户端 IP 地址的字符数组
    // INET6_ADDRSTRLEN 是 IPv6 地址的最大长度（46 字节）
    // 初始化为全 0
    char ipStr[INET6_ADDRSTRLEN] = {0};

    // 判断客户端地址类型并提取 IP 地址
    // ss_family 表示地址族：AF_INET（IPv4）或 AF_INET6（IPv6）
    
    if (clientAddress.ss_family == AF_INET) {
        // IPv4 地址处理
        // 注释：IPv4
        
        // 将 sockaddr_storage 转换为 sockaddr_in（IPv4 结构）
        struct sockaddr_in *addr_in = (struct sockaddr_in *)&clientAddress;
        
        // inet_ntop() 将二进制 IP 转换为字符串格式
        // 参数：地址族、IP 指针、输出缓冲区、缓冲区大小
        //
        // =================== 代码解析 ===================
        //
        // inet_ntop(AF_INET, &(addr_in->sin_addr), ipStr, sizeof(ipStr));  <- 第465行
        //
        // 这一行的含义：
        //
        // 1. inet_ntop
        //    - 函数名：Internet Address to Presentation
        //    - "ntop" = network to presentation（网络转显示格式）
        //    - 功能：将二进制 IP 地址转换为可读字符串格式
        //    - 头文件：<arpa/inet.h> 或 <winsock2.h>
        //
        // 2. AF_INET
        //    - 第一个参数：地址族（Address Family）
        //    - AF_INET 表示 IPv4
        //    - 其他值：AF_INET6（IPv6）、AF_UNIX（本地套接字）
        //    - 这里告诉函数要处理 IPv4 格式的地址
        //
        // 3. &(addr_in->sin_addr)
        //    - 第二个参数：输入的二进制 IP 地址
        //    - addr_in 是指向 sockaddr_in 结构体的指针
        //    - -> 是指针解引用运算符，等价于 (*addr_in).sin_addr
        //    - & 是取地址运算符
        //    - &("内容") 表示获取这个内容的地址
        //    - 整个表达式：获取 sin_addr 成员的地址
        //    - sin_addr 存放的是二进制格式的 IPv4 地址
        //
        // 4. ipStr
        //    - 第三个参数：输出缓冲区（存放转换后的字符串）
        //    - 这是一个字符数组，之前已经初始化为全 0
        //    - 函数会将转换后的字符串存到这里
        //
        // 5. sizeof(ipStr)
        //    - 第四个参数：输出缓冲区的大小
        //    - sizeof(ipStr) = 46（INET6_ADDRSTRLEN）
        //    - 确保函数不会超出缓冲区边界
        //
        // 转换示例：
        //    - 输入（二进制）：C0 A8 01 01
        //    - 输出（字符串）："192.168.1.1"
        //
        // 为什么需要这个函数？
        //    - 计算机内部以二进制形式存储 IP 地址
        //    - 人类以字符串形式识别 IP 地址
        //    - 这个函数是两者之间的桥梁
        //
        inet_ntop(AF_INET, &(addr_in->sin_addr), ipStr, sizeof(ipStr));
    } 
    else if (clientAddress.ss_family == AF_INET6) {
        // IPv6 地址处理
        // 注释：IPv6
        
        // 将 sockaddr_storage 转换为 sockaddr_in6（IPv6 结构）
        struct sockaddr_in6 *addr_in6 = (struct sockaddr_in6 *)&clientAddress;
        
        // 转换 IPv6 地址为字符串格式
        inet_ntop(AF_INET6, &(addr_in6->sin6_addr), ipStr, sizeof(ipStr));
    } 
    else {
        // 未知地址类型
        // 复制 "Unknown AF" 到 IP 字符串
        strcpy(ipStr, "Unknown AF");
    }

    // 记录客户端连接日志
    // 显示会话 ID 和客户端 IP 地址
    LOG(NOTICE, "Client connected, sessionId=%u, IP=%s", clientSessionId, ipStr);

    // 将客户端 IP 地址保存到映射表中
    // 使用互斥锁保护线程安全
    {
        // lock_guard 是 C++11 的 RAII 锁管理类
        // 构造时自动加锁，析构时自动解锁
        std::lock_guard<std::mutex> lock(clientIpMutex_);
        
        // 将 clientSessionId 和 ipStr 添加到 map 中
        // map[key] = value 会插入或更新键值对
        clientIpMap_[clientSessionId] = ipStr;
    }

    // 调用基类的 getStreamParameters 方法
    // 基类方法会设置：
    //   - 服务器端口
    //   - 目标地址
    //   - 流令牌等
    OnDemandServerMediaSubsession::getStreamParameters(clientSessionId,
                                                       clientAddress,
                                                       clientRTPPort,
                                                       clientRTCPPort,
                                                       tcpSocketNum,
                                                       rtpChannelId,
                                                       rtcpChannelId,
                                                       tlsState,
                                                       destinationAddress,
                                                       destinationTTL,
                                                       isMulticast,
                                                       serverRTPPort,
                                                       serverRTCPPort,
                                                       streamToken);
}

// =================== deleteStream 实现 ===================

/**
 * 删除流
 * 
 * 当客户端断开连接（TEARDOWN 请求）时调用
 * 移除客户端 IP 记录，并调用基类方法清理资源
 * 
 * 参数 clientSessionId 客户端会话 ID
 * 参数 streamToken 流令牌（引用，可以被修改）
 */
void CamUbicastServerMediaSubsession::deleteStream(unsigned clientSessionId, void *&streamToken)
{
    // 用于存储要删除的 IP 地址
    std::string ip;
    
    // 从映射表中查找并删除客户端记录
    // 使用互斥锁保护线程安全
    {
        // 创建锁守卫，自动加锁
        std::lock_guard<std::mutex> lock(clientIpMutex_);
        
        // 在 map 中查找 clientSessionId
        // find() 返回迭代器，如果找不到返回 end()
        auto it = clientIpMap_.find(clientSessionId);
        
        // 检查是否找到
        if (it != clientIpMap_.end()) {
            // 找到，保存 IP 地址
            ip = it->second;
            // second 是 pair 的第二个元素（value）
            
            // 从 map 中删除该元素
            // erase() 会释放内存
            clientIpMap_.erase(it);
        }
    }

    // 记录客户端断开连接日志
    if (!ip.empty()) {
        // 如果有 IP 地址，显示 IP
        LOG(NOTICE, "Client disconnected, sessionId=%u, IP=%s", clientSessionId, ip.c_str());
    } else {
        // 如果没有 IP 地址（未找到记录）
        LOG(NOTICE, "Client disconnected, sessionId=%u, IP unknown", clientSessionId);
    }

    // =================== 第619行调用说明 ===================
    //
    // OnDemandServerMediaSubsession::deleteStream()
    //   - OnDemandServerMediaSubsession 是 live555 库的基类
    //   - deleteStream() 方法定义在 live555 的 OnDemandServerMediaSubsession.hh 中
    //   - 功能：清理该子会话分配的所有资源
    //
    // 参数说明：
    //   - clientSessionId: 客户端会话 ID，用于标识要删除的流
    //   - streamToken: 流令牌，标识具体的流对象
    //
    // 资源清理包括：
    //   - 释放 RTP 发送器（H264VideoRTPSink）
    //   - 释放视频源（FramedSource）
    //   - 关闭网络端口
    //   - 清理相关内存
    //
    OnDemandServerMediaSubsession::deleteStream(clientSessionId, streamToken);
}

