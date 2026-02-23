/**
 * CamUnicastServerMediaSubsession.h - 单播媒体子会话头文件
 * 
 * =================== 文件功能概述 ===================
 * 
 * 本文件声明了 CamUbicastServerMediaSubsession 类，继承自 Live555 的
 * OnDemandServerMediaSubsession，用于创建单播视频流会话。
 * 
 * =================== 核心功能 ===================
 * 
 * | 功能 | 说明 |
 * |------|------|
 * | 单播传输 | 支持单个客户端连接的视频流 |
 * | RTP 封装 | 将 H.264 视频封装为 RTP 数据包 |
 * | 客户端管理 | 记录连接客户端的 IP 地址 |
 * | 按需创建 | 客户端请求时才创建流 |
 * 
 * =================== 继承关系 ===================
 * 
 * CamUbicastServerMediaSubsession
 *     ↓ 继承
 * OnDemandServerMediaSubsession
 *     ↓ 继承
 * ServerMediaSubsession
 *     ↓ 继承
 * Medium
 * 
 * =================== 数据流程 ===================
 * 
 *     [客户端 SETUP 请求]
 *             │
 *             ▼
 *     [getStreamParameters()]
 *             │
 *             ▼
 *     [createNewStreamSource()] ──> 创建视频源
 *             │
 *             ▼
 *     [createNewRTPSink()] ──────> 创建 RTP 发送器
 *             │
 *             ▼
 *     [客户端 PLAY 请求]
 *             │
 *             ▼
 *     [RTP 数据包发送]
 * 
 * =================== 依赖库 ===================
 * 
 * | 库 | 用途 |
 * |---|------|
 * | OnDemandServerMediaSubsession | 按需媒体子会话基类 |
 * | StreamReplicator | 流复制器，支持多客户端 |
 * | H264VideoRTPSink | H.264 视频 RTP 发送器 |
 * | H264VideoStreamDiscreteFramer | H.264 视频帧组装器 |
 * | mutex/string/map | C++ 标准库 |
 * 
 */

#ifndef CAM_UNICAST_SERVER_MEDIA_SUBSESSION_H  // 防止重复包含的宏定义
#define CAM_UNICAST_SERVER_MEDIA_SUBSESSION_H  // 定义宏

// =================== 头文件包含 ===================

// Live555 库头文件

#include <OnDemandServerMediaSubsession.hh>  // 按需媒体子会话基类，用于单播传输
#include <StreamReplicator.hh>  // 流复制器，允许一个视频源被多个客户端共享
#include <H264VideoRTPSink.hh>  // H.264 视频 RTP 发送器，负责封装 RTP 包
#include <H264VideoStreamDiscreteFramer.hh>  // H.264 视频帧组装器，处理 NAL 单元

// C++ 标准库头文件

#include <mutex>  // 互斥锁，用于线程同步，保护共享数据
#include <string>  // 字符串类
#include <map>  // 映射容器，存储 key-value 对

// =================== 类声明 ===================

/**
 * CamUbicastServerMediaSubsession 类
 * 
 * 单播媒体子会话类，继承自 Live555 的 OnDemandServerMediaSubsession
 * 用于处理单个客户端的视频流传输请求
 * 
 * 主要功能：
 * - 响应客户端的 RTSP SETUP 请求
 * - 创建视频源和 RTP 发送器
 * - 管理客户端连接信息
 * - 发送 H.264 视频流
 */
class CamUbicastServerMediaSubsession : public OnDemandServerMediaSubsession
//                          ↑
//    =================== 为什么这里有 public？ ===================
//
//  这是两个不同的 public，但都用了同一个关键字：
//
//  第 91 行的 public：类继承声明
//  第 93 行的 public：成员访问限定符
//
//  解释：
//
//  1. 第 91 行 "class A : public B"
//     - 这是类继承声明
//     - public 表示公有继承
//     - 意思是：CamUbicastServerMediaSubsession 公有地继承 OnDemandServerMediaSubsession
//
//  2. 第 93 行 "public:"
//     - 这是成员访问限定符
//     - 表示后续成员是公有的
//
//  对比：
//
//  | 位置 | 语法 | 含义 |
//  |------|------|------|
//  | 第91行 | class A : public B | 公有继承 B 类 |
//  | 第93行 | public: | 公有成员区域 |
//
//  继承方式三种：
//
//  | 继承方式 | 基类 public | 基类 protected | 基类 private |
//  |----------|------------|---------------|---------------|
//  | public | public | protected | 不可见 |
//  | protected | protected | protected | 不可见 |
//  | private | private | private | 不可见 |
//
//  本项目使用公有继承：
//    class CamUbicastServerMediaSubsession : public OnDemandServerMediaSubsession
//    {
//    public:
public:  // 公有成员，对外可见

    /**
     * createNew 静态工厂方法
     * 
     * 创建 CamUbicastServerMediaSubsession 实例的工厂方法
     * 使用工厂模式而不是直接调用构造函数
     *
     * =================== createNew 解释 ===================
     *
     * createNew 是 C++ 中常用的【工厂方法】命名规范
     *
     * 为什么叫 createNew？
     *   - Live555 库的设计规范
     *   - createNew = 创建并返回新对象
     *   - 类似于 C++ 的 new 关键字
     *
     * 为什么不直接用构造函数？
     *   - 构造函数失败时无法返回 nullptr
     *   - 工厂方法可以返回 nullptr 表示失败
     *   - 可以隐藏对象创建的复杂逻辑
     *
     * 对比：
     *
     * | 方式 | 写法 | 失败处理 |
     * |------|------|----------|
     * | 构造函数 | new CamClass() | 抛异常 |
     * | 工厂方法 | createNew() | 返回 nullptr |
     *
     * 示例：
     *
     * // 构造函数方式
     * CamClass* obj = new CamClass();  // 失败抛异常
     *
     * // 工厂方法方式
     * CamClass* obj = CamClass::createNew();  // 失败返回 nullptr
     * if (!obj) { /* 处理错误 */ }
     *
     * Live555 库中的工厂方法：
     *   - RTSPServer::createNew()
     *   - CamFramedSource::createNew()
     *   - ServerMediaSession::createNew()
     *   - ... 都是同样的模式
     *
     * @param env Live555 运行环境引用
     * @param replicator 流复制器指针，用于共享视频源
     * @param estBitrate 预估码率（kbps），用于 RTP 发送
     * @param udpDatagramSize UDP 数据包大小（字节）
     * @return 返回新创建的实例指针，失败返回 nullptr
     * 
     * 使用示例：
     *   auto subsession = CamUbicastServerMediaSubsession::createNew(
     *       env, replicator, 2000, 1500);
     */
    static CamUbicastServerMediaSubsession *
    createNew(UsageEnvironment &env, StreamReplicator *replicator, size_t estBitrate, size_t udpDatagramSize);

protected:  // 保护成员，派生类可以访问

    /**
     * replicator_ 指针
     * 
     * 流复制器指针
     * 用于在多个客户端之间共享同一个视频源
     * 当多个客户端观看同一视频流时，只需一个视频源实例
     */
    StreamReplicator *replicator_;

    /**
     * estBitrate_ 变量
     * 
     * 预估视频码率（kbps）
     * 用于 RTP 发送时的带宽估计和拥塞控制
     * 从配置文件读取，默认 2000 kbps
     */
    size_t estBitrate_;

    /**
     * udpDatagramSize_ 变量
     * 
     * UDP 数据包最大大小（字节）
     * 通常设置为 1500，与 MTU 保持一致避免分片
     */
    size_t udpDatagramSize_;

    /**
     * 受保护构造函数
     * 
     * 只能在类内部或派生类中调用
     * 通过 createNew 工厂方法创建实例
     * 
     * @param env Live555 运行环境引用
     * @param replicator 流复制器指针
     * @param estBitrate 预估码率
     * @param udpDatagramSize UDP 数据包大小
     */
    CamUbicastServerMediaSubsession(UsageEnvironment &env,
                                    StreamReplicator *replicator,
                                    size_t estBitrate,
                                    size_t udpDatagramSize);

    /**
     * 创建新的视频流源（覆盖基类方法）
     * 
     * 当客户端发起连接时调用此方法创建视频源
     * 使用 StreamReplicator 创建可共享的视频源
     * 
     * @param clientSessionId 客户端会话 ID，用于区分不同客户端
     * @param estBitrate 输出参数，实际码率估计值
     * @return 返回创建的视频源指针
     * 
     * override 关键字：
     *   表示这是覆盖基类的虚函数
     *   编译器会检查基类是否有同名虚函数
     */
    FramedSource *createNewStreamSource(unsigned clientSessionId, unsigned &estBitrate) override;

    /**
     * 创建新的 RTP 发送器（覆盖基类方法）
     * 
     * 创建 H.264 视频 RTP 发送器
     * 将视频数据封装为 RTP 数据包发送
     * 
     * @param rtpGroupsock RTP 组播套接字
     * @param rtpPayloadTypeIfDynamic RTP 负载类型（动态，96）
     * @param inputSource 输入视频源
     * @return 返回创建的 RTP 发送器指针
     */
    RTPSink *createNewRTPSink(Groupsock *rtpGroupsock,
                              unsigned char rtpPayloadTypeIfDynamic,
                              FramedSource *inputSource) override;

    /**
     * 获取流参数（覆盖基类方法）
     * 
     * 当客户端发起 SETUP 请求时调用
     * 设置流传输的各种参数：端口、TTL 等
     * 
     * @param clientSessionId 客户端会话 ID
     * @param clientAddress 客户端地址
     * @param clientRTPPort 客户端 RTP 端口
     * @param clientRTCPPort 客户端 RTCP 端口
     * @param tcpSocketNum TCP 套接字编号（用于 TCP 传输）
     * @param rtpChannelId RTP 通道 ID
     * @param rtcpChannelId RTCP 通道 ID
     * @param tlsState TLS 状态（用于加密传输）
     * @param destinationAddress 目标地址（输出）
     * @param destinationTTL 生存时间（输出）
     * @param isMulticast 是否组播（输出）
     * @param serverRTPPort 服务器 RTP 端口（输出）
     * @param serverRTCPPort 服务器 RTCP 端口（输出）
     * @param streamToken 流令牌（输出），用于后续删除流
     */
    void getStreamParameters(unsigned clientSessionId,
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
                             void *&streamToken) override;

    /**
     * 删除流（覆盖基类方法）
     * 
     * 当客户端断开连接（TEARDOWN 请求）时调用
     * 清理该客户端相关的资源
     * 
     * @param clientSessionId 客户端会话 ID
     * @param streamToken 流令牌（输入）
     */
    void deleteStream(unsigned clientSessionId, void *&streamToken) override;

private:  // 私有成员，仅类内部可见

    /**
     * clientIpMutex_ 互斥锁
     * 
     * 保护客户端 IP 映射表的互斥锁
     * 因为多个客户端可能同时访问 map
     * 需要加锁保证线程安全
     */
    std::mutex clientIpMutex_;

    /**
     * clientIpMap_ 映射表
     * 
     * 存储客户端会话 ID 到 IP 地址的映射
     * 用于记录哪些客户端连接了视频流
     * 
     * key: 客户端会话 ID（unsigned）
     * value: 客户端 IP 地址（string）
     * 
     * 示例：
     *   clientIpMap_[1] = "192.168.1.100"
     *   clientIpMap_[2] = "192.168.1.101"
     */
    std::map<unsigned, std::string> clientIpMap_;
};

#endif  // 结束 #ifndef 条件编译
