/**
 * CamFramedSource.cc - 视频帧数据源实现
 * 
 * =================== 功能概述 ===================
 * 本文件实现了 CamFramedSource 类，作为 Live555 媒体的帧数据源。
 * 它桥接了 TransCoder（视频采集/编码模块）和 Live555 RTSP 服务器，
 * 负责将编码后的视频帧数据按 Live555 的 FramedSource 接口规范提供给 RTSP 流。
 * 
 * =================== 数据流 ===================
 * 
 *     [摄像头] --YUV帧--> [TransCoder] --H.264编码帧--> [CamFramedSource]
 *                                                                  |
 *                                                                  v
 *                                                     [Live555 RTSP Server]
 *                                                                  |
 *                                                                  v
 *                                                    [RTSP 客户端播放器]
 * 
 * =================== 与 Live555 的关系 ===================
 * 
 * CamFramedSource 继承自 Live555 的 FramedSource 类，
 * 是 Live555 媒体框架中的帧数据提供者。
 * Live555 通过调用 doGetNextFrame() 方法周期性获取视频帧，
 * 然后将帧数据封装成 RTP 包发送给 RTSP 客户端。
 * 
 * =================== 核心机制 ===================
 * 
 * 1. 事件触发机制：
 *    - 使用 createEventTrigger() 创建事件触发器
 *    - 当编码器产出新数据时，通过 triggerEvent() 通知 Live555
 *    - Live555 随后调用 doGetNextFrame() 获取数据
 * 
 * 2. 双缓冲机制：
 *    - encodedDataBuffer：编码数据的缓冲区队列
 *    - encodedData：当前待发送的帧数据
 *    - 使用互斥锁 encodedDataMutex 保证线程安全
 * 
 * 3. 回调机制：
 *    - transcoder_.setOnEncoderDataCallback() 注册数据到达回调
 *    - 当 TransCoder 完成编码后，调用 onEncodedData() 通知本类
 */

#include "CamFramedSource.h"  // 包含 CamFramedSource 类声明
#include "log.h"              // 包含日志记录功能

/**
 * createNew - 静态工厂方法，创建 CamFramedSource 实例
 * @param env Live555 的 UsageEnvironment 环境对象
 * @param transcoder TransCoder 实例引用（视频采集/编码模块）
 * @return 新创建的 CamFramedSource 指针
 * 
 * 这是 CamFramedSource 的推荐创建方式，符合 Live555 的设计模式。
 * 使用此方法而不是直接调用构造函数，可以方便地添加额外的创建逻辑（如错误处理）。
 */
CamFramedSource *CamFramedSource::createNew(UsageEnvironment &env, TransCoder &transcoder)
{
    return new CamFramedSource(env, transcoder);
}

/**
 * CamFramedSource 构造函数
 * @param env Live555 的 UsageEnvironment 环境对象
 * @param transcoder TransCoder 实例引用
 * 
 * 构造函数完成以下初始化工作：
 * 1. 调用父类 FramedSource 的构造函数
 * 2. 创建事件触发器（用于异步通知机制）
 * 3. 预分配编码数据缓冲区
 * 4. 注册编码数据回调函数
 * 5. 启动 TransCoder 开始视频采集和编码
 * 6. 分离 TransCoder 线程（使其独立运行）
 */
CamFramedSource::CamFramedSource(UsageEnvironment &env, TransCoder &transcoder) :
    FramedSource(env),  // 初始化父类 FramedSource
    transcoder_(transcoder),  // 初始化 TransCoder 引用
    eventTriggerId(0),  // 初始化事件触发器 ID
    max_nalu_size_bytes(0)  // 初始化最大 NALU 大小
{
    // 创建事件触发器，用于触发帧数据投递
    // deliverFrame0 是回调函数，当事件被触发时被调用
    eventTriggerId = envir().taskScheduler().createEventTrigger(CamFramedSource::deliverFrame0);
    // 预分配 5 个元素的容量，用于存储编码后的数据块
    // reserve 只是预分配内存，不会改变 size()
    encodedDataBuffer.reserve(5);

    // 设置 TransCoder 的编码数据回调函数
    // 当 TransCoder 完成一帧的编码后，会调用 onEncodedData() 方法
    // std::bind 绑定当前对象的 this 指针和占位符
    transcoder_.setOnEncoderDataCallback(std::bind(&CamFramedSource::onEncodedData, this, std::placeholders::_1));

    // 打印日志，显示开始捕获视频的设备名称
    LOG(INFO, "Starting to capture and encoder video from video %s",
        transcoder_.getConfig().device_name.c_str());

    // 启动 TransCoder，开始视频采集和编码流程
    transcoder_.start();
    // 分离 TransCoder 线程，使其成为独立运行的线程
    // detach() 后线程会在后台运行，生命周期独立于对象
    transcoder_.detach();
}

/**
 * ~CamFramedSource 析构函数
 * 
 * 析构函数负责清理资源：
 * 1. 停止 TransCoder（停止视频采集和编码）
 * 2. 删除事件触发器（防止内存泄漏）
 * 3. 清空并收缩编码数据缓冲区（释放内存）
 */
CamFramedSource::~CamFramedSource()
{
    // 停止 TransCoder，终止视频采集和编码
    transcoder_.stop();

    // 从任务调度器中删除事件触发器
    // 这是 Live555 的资源清理要求，防止触发器泄露
    envir().taskScheduler().deleteEventTrigger(eventTriggerId);
    // 清空缓冲区中的所有元素
    encodedDataBuffer.clear();
    // 收缩缓冲区容量到当前大小，释放多余内存
    encodedDataBuffer.shrink_to_fit();
}

/**
 * onEncodedData - 编码数据到达回调函数
 * @param data 编码后的视频帧数据（使用右值引用，支持移动语义）
 * 
 * 这个函数由 TransCoder 调用，当编码器产出新的 H.264 帧时触发。
 * 它将数据存入缓冲区，并通知 Live555 有新数据可读。
 * 
 * 处理流程：
 * 1. 检查是否真的有客户端在等待数据（isCurrentlyAwaitingData）
 * 2. 将数据加入缓冲区队列（线程安全）
 * 3. 触发事件通知 Live555
 */
void CamFramedSource::onEncodedData(std::vector<uint8_t> &&data)
{
    // 检查当前是否真的有客户端在等待数据
    // 如果没有客户端等待，接收数据没有意义，直接丢弃
    if (!isCurrentlyAwaitingData()) {
        return;
    }

    // 加锁保护共享资源 encodedDataBuffer
    // 使用 lock()/unlock() 手动管理锁
    encodedDataMutex.lock();
    // 使用 emplace_back 添加元素，避免多次拷贝
    // 使用 std::move 转移 data 的所有权，提高效率
    encodedDataBuffer.emplace_back(std::move(data));
    // 解锁
    encodedDataMutex.unlock();

    // 触发事件，通知 Live555 有新数据可读
    // eventTriggerId 标识要触发的事件
    // this 传递给回调函数的 clientData 参数
    envir().taskScheduler().triggerEvent(eventTriggerId, this);
}

/**
 * deliverFrame0 - 事件回调包装函数
 * @param clientData 指向 CamFramedSource 实例的指针
 * 
 * 这是一个静态函数，作为 createEventTrigger 创建的回调。
 * 它将 clientData 转换为 CamFramedSource 指针，
 * 然后调用实例方法 deliverData()。
 * 
 * 为什么要包装？
 * Live555 的事件回调函数签名是固定的 (void *clientData)，
 * 而 deliverData() 是实例方法，需要 this 指针。
 */
void CamFramedSource::deliverFrame0(void *clientData)
{
    // 将 clientData 强制转换为 CamFramedSource 指针
    ((CamFramedSource *)clientData)->deliverData();
}

/**
 * deliverData - 执行实际的数据投递
 * 
 * 这个函数执行实际的帧数据投递操作：
 * 1. 从缓冲区取出最新的编码数据
 * 2. 处理数据大小超过缓冲区的情况
 * 3. 设置时间戳
 * 4. 拷贝数据到 Live555 的目标缓冲区
 * 5. 调用 afterGetting 通知 Live555 数据已就绪
 * 
 * 注意：
 * - 这里的 fTo, fFrameSize, fPresentationTime 等成员来自 FramedSource 基类
 * - Live555 使用这些成员来构建 RTP 包
 */
void CamFramedSource::deliverData()
{
    // 再次检查是否真的有客户端在等待数据
    // 可能在等待过程中客户端已经断开连接
    if (!isCurrentlyAwaitingData()) {
        return;
    }

    // 加锁保护缓冲区
    encodedDataMutex.lock();
    // 取出缓冲区中最后一个元素（最新编码的帧）
    // 使用 std::move 避免拷贝，提高效率
    encodedData = std::move(encodedDataBuffer.back());
    // 移除已取出的元素
    encodedDataBuffer.pop_back();
    // 解锁
    encodedDataMutex.unlock();

    // 记录最大 NALU 大小（用于调试和优化）
    if (encodedData.size() > max_nalu_size_bytes) {
        max_nalu_size_bytes = encodedData.size();
    }

    // 检查编码数据是否超过 Live555 分配的最大缓冲区
    if (encodedData.size() > fMaxSize) {
        // 如果数据过大，拷贝最大允许大小的数据
        fFrameSize = fMaxSize;
        // 记录被截断的字节数
        fNumTruncatedBytes = static_cast<unsigned int>(encodedData.size() - fMaxSize);
        // 打印警告日志
        LOG(WARN, "Exceeded max size, truncated: %d, size: %d", fNumTruncatedBytes, encodedData.size());
    } else {
        // 数据大小正常，直接设置帧大小
        fFrameSize = static_cast<unsigned int>(encodedData.size());
    }

    // 获取当前时间作为帧的显示时间戳
    // 这个时间戳会写入 RTP 包的扩展头
    // Live555 文档建议使用实际帧的捕获时间，但这里使用当前时间
    gettimeofday(&fPresentationTime, nullptr);

    // 拷贝编码数据到 Live555 的目标缓冲区 fTo
    // Live555 文档强调：不能改变 fTo 的地址，只能拷贝数据
    // 因为 Live555 内部可能缓存了这个地址
    memcpy(fTo, encodedData.data(), fFrameSize);

    // 调用 afterGetting 通知 Live555 成功获取了一帧数据
    // 这是 FramedSource 接口的关键调用
    // Live555 随后会将这帧数据封装成 RTP 包发送出去
    FramedSource::afterGetting(this);
}

/**
 * doGetNextFrame - Live555 接口方法，获取下一帧数据
 * 
 * 这是 FramedSource 基类的纯虚函数，必须由子类实现。
 * Live555 在需要发送新帧时会调用此方法。
 * 
 * 执行逻辑：
 * 1. 如果缓冲区中有数据，直接调用 deliverData() 发送
 * 2. 如果没有数据，设置 fFrameSize = 0 并返回
 * 
 * 注意：
 * - 如果没有数据，这个函数不会阻塞，而是立即返回
 * - Live555 会在之后再次尝试获取数据
 */
void CamFramedSource::doGetNextFrame()
{
    // 检查编码数据缓冲区是否非空
    if (!encodedDataBuffer.empty()) {
        // 如果有数据，调用 deliverData() 执行实际的数据投递
        deliverData();
    } else {
        // 如果没有数据，将帧大小设置为 0 并返回
        // fFrameSize = 0 表示没有数据可供发送
        fFrameSize = 0;
        return;
    }
}

/**
 * doStopGettingFrames - 停止获取帧
 * 
 * 当 RTSP 客户端断开连接或不再需要视频流时，
 * Live555 会调用此方法通知数据源停止工作。
 * 
 * 重写此函数可以：
 * 1. 打印日志
 * 2. 清理与特定客户端相关的资源
 * 3. 调用父类的实现
 */
void CamFramedSource::doStopGettingFrames()
{
    // 打印停止获取帧的日志
    LOG(NOTICE, "Stop getting frames from the camera: %s", transcoder_.getConfig().device_name.c_str());
    // 调用父类的实现，执行 Live555 标准停止流程
    FramedSource::doStopGettingFrames();
}
