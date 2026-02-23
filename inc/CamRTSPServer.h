/**
 * CamRTSPServer.h - RTSP 服务器头文件
 * 
 * =================== 文件功能概述 ===================
 * 
 * 本文件声明了 CamRTSPServer 类，用于创建和管理 RTSP 视频流服务器。
 * 基于 Live555 开源库实现，提供实时视频流传输服务。
 * 
 * =================== 依赖库 ===================
 * 
 * | 库 | 用途 |
 * |---|------|
 * | Live555 | RTSP 服务器核心实现 |
 * | CamFramedSource | 自定义视频帧源 |
 * | CamUnicastServerMediaSubsession | 单播媒体子会话 |
 * 
 * =================== 使用示例 ===================
 * 
 * // 创建 RTSP 服务器
 * CamRTSPServer server;
 * 
 * // 添加视频转码器
 * server.addTranscoder(transcoder);
 * 
 * // 启动服务器（阻塞）
 * server.run();
 * 
 */

#ifndef CAM_RTSP_SERVER_H  // 如果未定义 CAM_RTSP_SERVER_H 宏
#define CAM_RTSP_SERVER_H  // 定义 CAM_RTSP_SERVER_H 宏，防止重复包含

// =================== 头文件包含 ===================

// 以下是 Live555 流媒体库的必需头文件
// Live555 是一个开源的 C++ 流媒体库，用于实现 RTSP/RTP 服务器

#include <UsageEnvironment.hh>  // Live555 运行环境抽象层，用于日志和错误输出
#include <BasicUsageEnvironment.hh>  // Live555 基础运行环境实现
#include <GroupsockHelper.hh>  // Live555 网络套接字辅助函数
#include <liveMedia.hh>  // Live555 核心媒体库，包含 RTSP/RTP 相关类定义

#include <string>  // C++ 标准字符串类，用于 std::string

#include "CamFramedSource.h"  // 自定义视频帧源类的头文件
#include "CamUnicastServerMediaSubsession.h"  // 单播媒体子会话类的头文件

// =================== 类声明 ===================

/**
 * CamRTSPServer 类
 * 
 * RTSP 服务器类，负责：
 * - 读取配置文件
 * - 创建 Live555 运行环境
 * - 初始化 RTSP 服务器
 * - 管理媒体会话
 * - 处理客户端连接
 */
class CamRTSPServer
{
public:  // 公有成员，对外可见
    /**
     * Config_t 结构体
     * 
     * 服务器配置参数结构体，存储 RTSP 服务器的各项配置
     */
    typedef struct {
        int rtspPort;          // RTSP 服务器监听端口号，默认 8554
        std::string streamName;  // 流名称，用于构建 RTSP URL 的一部分
        int maxPacketSize;     // 单个 RTP 数据包的最大大小（字节），默认 1500
        int maxBufSize;        // 输出缓冲区最大大小（字节），默认 2000000
        bool isHttpEnable;     // 是否启用 HTTP 隧道，默认 false
        int httpPort;          // HTTP 隧道端口号，默认 8000
        int bitrate;           // 视频码率（kbps），默认 2000
    } Config_t;

    /**
     * CamRTSPServer 构造函数
     * 
     * 初始化 RTSP 服务器，执行以下操作：
     * - 读取配置文件 config.ini
     * - 创建 Live555 任务调度器
     * - 创建 Live555 运行环境
     * - 设置输出缓冲区大小
     */
    CamRTSPServer();

    /**
     * CamRTSPServer 析构函数
     * 
     * 释放服务器资源，执行以下操作：
     * - 关闭 RTSP 服务器
     * - 关闭所有视频源
     * - 回收 Live555 环境
     * - 释放任务调度器
     * - 清空转码器和视频源列表
     */
    ~CamRTSPServer();

    /**
     * 停止 RTSP 服务器
     * 
     * 设置停止标志，通知事件循环退出
     * 调用后，run() 函数会返回
     */
    void stopServer();

    /**
     * 添加视频转码器
     * 
     * 将一个视频转码器添加到服务器中
     * 后续会在 run() 中为每个转码器创建媒体会话
     * 
     * @param transcoder 共享指针，指向 TransCoder 对象
     */
    void addTranscoder(std::shared_ptr<TransCoder> transcoder);

    /**
     * 运行 RTSP 服务器
     * 
     * 启动 RTSP 服务器并进入事件循环，这是阻塞函数
     * 函数会一直运行，直到 stopServer() 被调用
     * 
     * 主要工作：
     * 1. 创建 RTSP 服务器对象
     * 2. 配置 HTTP 隧道（如果启用）
     * 3. 为每个转码器创建媒体会话
     * 4. 进入事件循环等待客户端连接
     */
    void run();

private:  // 私有成员访问限定符，表示以下成员只能在类内部访问，派生类和类外部无法访问
    //
    // =================== private 关键字说明 ===================
    //
    // C++ 中有三种成员访问限定符：
    //
    // | 限定符 | 类内部 | 派生类 | 类外部 |
    // |--------|--------|--------|--------|
    // | public | ✓ | ✓ | ✓ |
    // | protected | ✓ | ✓ | ✗ |
    // | private | ✓ | ✗ | ✗ |
    //
    // private 的特点：
    //   - 类内部可以访问
    //   - 派生类不能直接访问（不能继承）
    //   - 类外部（其他类/函数）不能访问
    //   - 友元函数可以访问（但本类没有友元）
    //
    // 为什么使用 private：
    //   - 封装数据，防止外部随意修改
    //   - 隐藏实现细节，只暴露公有接口
    //   - 保护类内部状态的一致性
    //
    // 派生类会不会继承 private 成员？
    //   - 会继承，但不能直接访问
    //   - 私有成员仍然存在于派生类对象中
    //   - 派生类只能通过基类的公有/保护方法来间接访问
    //
    // 示例：
    //   class Base {
    //   private: int money;  // 私有成员
    //   };
    //   class Derived : public Base {
    //       void test() {
    //           money = 100;  // 错误！不能直接访问基类的 private 成员
    //       }
    //   };
    //

    /**
     * watcher_ 变量
     * 
     * 事件循环控制标志，用于控制 doEventLoop() 的退出
     * - 0：正常运行
     * - 非 0（通常是 's'）：请求停止
     */
    char watcher_;

    /**
     * scheduler_ 指针
     * 
     * Live555 任务调度器指针
     * 负责管理所有定时任务和 I/O 事件
     * 在构造函数中创建，析构函数中释放
     *
     * =================== 成员变量声明说明 ===================
     *
     * 这不是类实例化，而是声明一个【指针成员变量】
     *
     * 解释：
     *   - TaskScheduler 是类名（来自 Live555 库）
     *   - * 表示这是一个指针
     *   - scheduler_ 是变量名
     *
     * 对比：
     *   - 声明指针：TaskScheduler *scheduler_;  // 只是声明一个指针，没有创建对象
     *   - 实例化：scheduler_ = new TaskScheduler();  // 创建对象，指针指向它
     *
     * 为什么用指针？
     *   - Live555 库使用工厂模式创建对象
     *   - createNew() 返回指针，我们不直接创建对象
     *   - 延迟创建：在需要时才创建对象
     *
     * 类实例化和指针声明的区别：
     *
     * | 写法 | 含义 | 内存 |
     * |------|------|------|
     * | TaskScheduler scheduler; | 栈上实例化 | 随函数结束释放 |
     * | TaskScheduler *scheduler_; | 指针声明 | 仅存地址，不占对象内存 |
     * | scheduler_ = new TaskScheduler(); | 堆上实例化 | 需手动 delete |
     *
     * 本项目中：
     *   - 声明：TaskScheduler *scheduler_;  // 头文件中
     *   - 实例化：scheduler_ = BasicTaskScheduler::createNew();  // 构造函数中
     *
     */
    TaskScheduler *scheduler_;

    /**
     * env_ 指针
     * 
     * Live555 运行环境指针
     * 用于日志输出和错误处理
     * 在构造函数中创建，析构函数中释放
     */
    UsageEnvironment *env_;

    /**
     * server_ 指针
     * 
     * RTSP 服务器对象指针
     * 在 run() 函数中创建
     * 用于处理客户端连接和媒体会话
     */
    RTSPServer *server_;

    /**
     * config 成员变量
     * 
     * 服务器配置结构体
     * 在构造函数中从配置文件读取
     * 存储所有服务器运行参数
     */
    Config_t config;

    /**
     * transcoders_ 容器
     * 
     * 视频转码器列表，存储所有已添加的转码器
     * 使用 shared_ptr 管理内存，自动引用计数
     * 
     * 用途：
     * - 在 run() 中遍历创建媒体会话
     * - 每个转码器对应一个视频流
     */
    std::vector<std::shared_ptr<TransCoder>> transcoders_;

    /**
     * allocatedVideoSources 容器
     * 
     * 已分配的视频源列表
     * 存储所有创建的 CamFramedSource 对象指针
     * 
     * 用途：
     * - 在析构函数中遍历释放资源
     * - 避免内存泄漏
     * 
     * 注意：存储的是原始指针，不是 shared_ptr
     * 需要手动调用 Medium::close() 释放
     */
    std::vector<FramedSource *> allocatedVideoSources;

    /**
     * 公告视频流
     * 
     * 输出视频流的 RTSP URL，供客户端播放
     * 
     * @param sms 服务器媒体会话对象指针
     * @param deviceName 设备名称，用于日志显示
     * 
     * 工作流程：
     * 1. 调用 server_->rtspURL(sms) 获取完整 RTSP URL
     * 2. 记录日志输出 URL
     * 3. 释放 URL 内存
     */
    void announceStream(ServerMediaSession *sms, const std::string &deviceName);

    /**
     * 添加媒体会话
     * 
     * 为指定的转码器创建完整的媒体会话
     * 包括：视频源、流复制器、子会话等
     * 
     * @param transoder 视频转码器共享指针
     * @param streamName 流名称（URL 的一部分）
     * @param streamDesc 流描述信息
     * 
     * 工作流程：
     * 1. 创建 CamFramedSource（视频源）
     * 2. 创建 StreamReplicator（流复制器，支持多客户端）
     * 3. 创建 ServerMediaSession（媒体会话）
     * 4. 添加单播子会话
     * 5. 注册到 RTSP 服务器
     * 6. 公告 RTSP URL
     */
    void addMediaSession(std::shared_ptr<TransCoder> transoder, 
                            const std::string &streamName, 
                            const std::string &streamDesc);
};

#endif  // 结束 #ifndef 条件编译
