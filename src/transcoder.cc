#include <list>          // 引入链表容器头文件，用于存储视频格式支持列表
#include <string.h>      // 引入字符串操作函数库，用于处理设备名称等字符串
#include <vector>        // 引入向量容器头文件，用于存储输入输出缓冲区
#include <functional>    // 引入函数对象库，用于实现编码后数据回调功能
#include "transcoder.h"  // 引入 TransCoder 类头文件
#include "INIReader.h"   // 引入 INI 配置文件读取器头文件
#include "log.h"         // 引入日志记录功能头文件

// 构造函数：创建 TransCoder 实例时自动调用
TransCoder::TransCoder()
{
    init();  // 调用初始化函数，完成所有资源配置和准备工作
}

// 析构函数：释放 TransCoder 实例时自动调用
TransCoder::~TransCoder()
{
    // 默认析构函数，目前为空实现，资源释放由其他成员函数负责
}

// 初始化函数：完成所有资源的配置、初始化和准备工作
void TransCoder::init()
{
    std::list<uint32_t> formatList;         // 用于存储支持的视频格式列表，初始化为空链表
    v4l2IoType ioTypeIn = IOTYPE_MMAP;      // 设置 V4L2 设备 IO 类型为内存映射模式，提高数据传输效率
    MppFrameFormat mpp_fmt;                 // 定义 MPP 框架格式变量，用于指定视频编码格式
    v4l2_buf_type buf_type;                 // 定义 V4L2 缓冲区类型变量，用于指定缓冲区用途

    // 创建 INI 配置文件读取器实例，读取项目配置
    INIReader configs("./configs/config.ini");
    if (configs.ParseError() < 0) {         // 检查配置文件是否成功读取
        LOG(ERROR, "read video config failed.");  // 读取失败时记录错误日志
        return;  // 配置读取失败，提前返回
    } else {
        config.width = configs.GetInteger("video", "width", 640);          // 从配置文件读取视频宽度，默认值为 640
        config.height = configs.GetInteger("video", "height", 480);        // 从配置文件读取视频高度，默认值为 480
        config.fps = configs.GetInteger("video", "fps", 30);               // 从配置文件读取帧率，默认值为 30 帧/秒
        config.fix_qp = configs.GetInteger("video", "fix_qp", 23);         // 从配置文件读取固定量化参数，默认值为 23
        config.device_name = configs.Get("video", "device", "/dev/video0");// 从配置文件读取摄像头设备路径，默认值为 /dev/video0
        config.rknn_thread = configs.GetInteger("rknn", "rknn_thread", 3); // 从配置文件读取 RKNN 线程数，默认值为 3
        config.rknn_thread = (config.rknn_thread > 6) ? 6 : config.rknn_thread; // 限制 RKNN 线程数不超过 6

        formatList.push_back(V4L2_PIX_FMT_YUYV);  // 向格式列表添加支持的 YUYV 像素格式
        mpp_fmt = MPP_FMT_YUV420P;                // 设置 MPP 框架格式为 YUV420P，这是常用的视频编码格式
        buf_type = V4L2_BUF_TYPE_VIDEO_CAPTURE;   // 设置 V4L2 缓冲区类型为视频捕获，用于从摄像头读取数据
    }

    // 创建 V4L2 设备参数对象，封装摄像头设备访问所需的所有参数
    V4L2DeviceParameters param(config.device_name.c_str(),
                               formatList,
                               config.width,
                               config.height,
                               config.fps,
                               ioTypeIn,
                               DEBUG);

    capture = V4l2Capture::create(param, buf_type);  // 使用参数创建 V4L2 捕获设备实例
    encodeData = (uint8_t *)malloc(capture->getBufferSize());  // 分配编码数据缓冲区，大小为摄像头缓冲区大小

    // 初始化编码器参数结构体，配置编码所需的参数
    Encoder_Param_t encoder_param{
        mpp_fmt,
        config.width,
        config.height,
        0,
        0,
        0,
        config.fps,
        config.fix_qp};

    // 创建 RK 硬件编码器实例，并使用配置参数进行初始化，准备进行视频编码
    // 使用new操作符动态分配 RkEncoder 对象，并传入 encoder_param 结构体作为构造参数
    // new是 C++ 中的动态内存分配运算符，返回一个指向新创建对象的指针
    // new 是 C++ 用来在堆上申请内存并调用构造函数的运算符。
    // new 是 C++ 的运算符，不仅负责内存分配，还会调用构造函数；而 malloc 只是简单的内存分配，不会调用构造函数。
    // new = 在堆上申请内存 + 调用构造函数 + 返回指针
    rk_encoder = new RkEncoder(encoder_param);
    // 初始化 RK 硬件编码器，准备进行视频编码
    // -> 用来通过"指针"访问对象的成员。
    rk_encoder->init();

    // 创建线程池，大小为配置的 RKNN 线程数
    // ThreadPool 是一个自定义的线程池类（定义在 inc/ThreadPool.h 中）
    // 数据类型：ThreadPool*（指针类型）
    // ThreadPool 类的核心成员：
    // - workers：std::vector<std::thread> 类型，存储工作线程对象
    // - tasks：std::queue<std::function<void()>> 类型，存储待执行任务队列
    // - queue_mutex：std::mutex 类型，任务队列的互斥锁
    // - condition：std::condition_variable 类型，用于线程间通信
    // - stop：bool 类型，线程池停止标志
    // 线程池工作原理：
    // 1. 构造函数创建指定数量的工作线程
    // 2. 每个工作线程在无限循环中等待任务
    // 3. 使用条件变量和互斥锁实现同步
    // 4. 当有任务添加到队列时，通知工作线程执行任务
    // 5. 任务执行完毕后，工作线程继续等待下一个任务
    m_pool = new ThreadPool(config.rknn_thread);

    // 创建 RKNN 实例列表，用于并行处理视频帧的目标检测任务
    for (int i = 0; i < config.rknn_thread; i++) {
        RkYolo *rkyolo = new RkYolo();  // 创建 RkYolo 实例
        // 初始化 RKNN 实例，将其绑定到特定的 NPU 核心（循环分配到 Core0、Core1、Core2）
        rkyolo->Init((rknn_core_mask)(1 << (i % 3)));
        // 把一个 rkyolo 对象加入到 m_rkyolo_list 这个 vector 容器中。
        m_rkyolo_list.push_back(rkyolo);
    }
    m_cur_yolo = 0;  // 初始化当前使用的 RKNN 实例索引
}

// 转码器主运行函数：继承自 MThread，作为线程执行的入口点
// 
// =================== 函数功能概述 ===================
// 该函数是一个无限循环的线程主函数，负责从摄像头采集视频帧、
// 并进行目标检测推理（H.264 编码可选择启用），最终输出编码后的视频流。
// 
// =================== 数据流程 ===================
// 
//     [摄像头 /dev/video0]
//            │
//            ▼
//     [V4L2 采集 YUYV 原始帧]
//            │
//            ▼
//     [判断输入缓冲区是否积压]
//            │
//     ┌───────┴───────┐
//     │               │
//     ▼               ▼
// [轮转 RKNN 实例]  [等 N 帧后编码]
//     │               │
//     ▼               ▼
// [目标检测推理]   [H.264 编码]
//     │               │
//     │               ▼
//     │        [RTSP 推流]
//     │
//     ▼
// [继续循环采集]
//
// =================== 详细步骤 ===================
//
// 步骤1：超时设置
//   - 设置 1 秒超时，用于检查摄像头是否可读
//
// 步骤2：检查摄像头状态
//   - 调用 capture->isReadable(&tv) 检查是否有新帧可读
//   - 返回值：1=可读，0=超时，-1=错误
//
// 步骤3：读取原始帧
//   - 从摄像头读取一帧 YUYV 原始数据
//   - 存入 m_in_buffer_list[m_cur_yolo]
//
// 步骤4：异步目标检测
//   - 绑定输入输出缓冲区到当前 RKNN 实例
//   - 提交推理任务到线程池（不阻塞采集）
//
// 步骤5：判断是否需要编码
//   - 当 m_in_buffer_list.size() >= rknn_thread 时
//   - 说明最早提交的推理任务已完成
//
// 步骤6：H.264 编码
//   - 使用 RK 硬件编码器对推理后的数据进行编码
//   - 输出 H.264 码流到 encodeData
//
// 步骤7：RTSP 推流
//   - 回调 onEncodedDataCallback 发送编码数据
//   - 移除已处理的输入帧
//
// =================== 关键技术点 ===================
//
// 1. 轮转调度：m_cur_yolo 在 0 ~ rknn_thread-1 之间轮转
//    - 实现多实例并行推理的负载均衡
//
// 2. 异步处理：
//    - 采集：主线程同步读取
//    - 推理：线程池异步执行
//    - 编码：与采集同步（需等待推理完成）
//
// 3. 帧同步机制：
//    - 只有当输入缓冲区积累到 rknn_thread 帧时才编码
//    - 确保总有至少一帧推理已完成
//
// =================== 循环条件 ===================
// for (;;) - 无限循环，直到外部终止线程
//   |
//   └── 每次循环：采集 1 帧 + 提交 1 次推理
//       每 N 次循环（N=rknn_thread）：编码 1 帧
//
void TransCoder::run()
{
    // 定义 timeval 类型的变量 tv，用于设置和管理超时控制
    // timeval 是 Linux 系统定义的标准时间结构，在 <sys/time.h> 头文件中声明
    // 它包含两个成员变量：
    // 1. tv_sec：时间的秒数部分（类型为 long）
    // 2. tv_usec：时间的微秒部分（类型为 long），范围从 0 到 999999
    // 这种结构可以精确地表示到微秒级的时间，非常适合需要高精度定时的场景
    // 在本项目中，主要用于设置摄像头读取操作的超时时间
    timeval tv;
    // 初始化输出缓冲区列表，大小为 RKNN 线程数，每个缓冲区大小与摄像头缓冲区一致
    // 初始化输出缓冲区列表，确保有足够的缓冲区来存储并行处理后的视频帧
    // 第一个参数 config.rknn_thread 表示要保留的缓冲区数量，与线程数相同
    // 第二个参数 std::vector<uint8_t>(capture->getBufferSize()) 表示每个缓冲区的大小和初始值
    // 缓冲区大小由 capture->getBufferSize() 计算得出，该函数通过 V4l2 接口获取视频设备的缓冲区大小
    // 具体计算方式为：对于 YUYV 格式的视频帧，大小 = 宽度 × 高度 × 2（每个像素 2 字节）
    // 例如，640x480 分辨率的 YUYV 格式视频帧大小为 640×480×2 = 614,400 字节（约 0.586 MB）
    // 对于其他格式，大小计算方式会有所不同，但都是由视频设备动态返回的
    // 这样设计的目的是：
    // 1. 每个 RKNN 实例有独立的输出缓冲区，避免线程间的数据竞争
    // 2. 缓冲区大小与输入大小一致，确保能完整存储处理后的视频数据
    // 3. 一次性分配所有缓冲区，避免在运行过程中频繁分配内存导致性能下降
    // 缓冲区大小通常以字节为单位，对于常见分辨率，大小在几十 KB 到几 MB 之间
    // m_out_buffer_list 输出缓冲区列表，存储处理后的视频帧，std::vector类型
    m_out_buffer_list.resize(config.rknn_thread, std::vector<uint8_t>(capture->getBufferSize()));
    for (;;) {  // 无限循环处理视频帧
        if (m_cur_yolo >= config.rknn_thread)  // 循环使用 RKNN 实例，防止索引越界
            m_cur_yolo = 0;

        tv.tv_sec = 1;  // 设置超时时间为 1 秒
        tv.tv_usec = 0;
        int startCode = 0;  // 用于存储编码后数据的起始码长度（3字节或4字节）
        int ret = capture->isReadable(&tv);  // 检查摄像头是否可读，超时时间为 1 秒

        if (ret == 1) {  // 摄像头当前可读，说明有一帧数据可获取
            // 为一帧原始图像分配与采集缓冲区相同大小的临时容器
            std::vector<uint8_t> data(capture->getBufferSize());
            // 将本次帧缓冲加入输入缓冲区列表，供异步推理使用
            // push_back 是 C++ STL 容器（尤其是 vector / list / deque） 里的一个函数，意思是：
            // 👉 把一个元素追加到容器末尾。
            m_in_buffer_list.push_back(data);
            // 记录输入缓冲区列表长度，便于观察积压情况
            LOG(INFO, "%ld \n", m_in_buffer_list.size());
            // 进入采集与推理准备阶段
            // 从 V4L2 设备读取一帧数据到当前输入缓冲区
            int resize = capture->read((char *)m_in_buffer_list.at(m_cur_yolo).data(), data.size());  // 返回实际读取字节数
            // 选择当前轮转到的 RKNN 推理实例
            // at() 是 STL 容器（如 vector、deque、array、string 等）的成员函数，用于访问指定索引的元素。
            // 它和 [] 类似，但更安全。
            RkYolo *cur_yolo = m_rkyolo_list.at(m_cur_yolo);  // 取出与索引对应的推理对象
            // 绑定输入与输出缓冲区给当前 RKNN 实例
            cur_yolo->SetBuffers(m_in_buffer_list.at(m_cur_yolo).data(), m_out_buffer_list.at(m_cur_yolo).data());  // 指定推理读写内存
            // 准备切换到下一个 RKNN 实例
            // 轮转索引递增，实现多实例并行推理
            m_cur_yolo++;
            // 清空上一帧编码结果长度，避免旧值干扰
            frameSize = 0;
            // 提交一次推理任务到线程池
            // enqueue 是 ThreadPool 的任务提交接口，负责异步调度线程执行
            // 任务为 RkYolo::Inference，对当前帧做目标检测，使用传入的宽高参数
            // 异步推理不阻塞采集
            m_pool->enqueue(&RkYolo::Inference, cur_yolo, config.width, config.height);
            // 检查是否积累到足够帧数，保证至少有一帧推理完成可用于编码
            // 输入缓冲区列表长度达到并行推理线程数时才执行编码
            // 如果未达到条件（m_in_buffer_list.size() < rknn_thread），
            // 则跳过以下编码代码块，直接进入下一次循环继续采集
            if (m_in_buffer_list.size() >= config.rknn_thread) {
                // 取出对应输出缓冲区的数据并进行编码
                // 输出编码后的比特流到 encodeData
                frameSize = rk_encoder->encode(m_out_buffer_list.at(m_cur_yolo % config.rknn_thread).data(), resize, encodeData);
                LOG(INFO, "encodeData size %d", frameSize);  // 记录编码后的比特流大小
                // 判断 H.264/H.265 起始码为 3 字节还是 4 字节
                // -> 是指针成员访问运算符：先解引用指针rk_encoder，再访问其成员函数startCode3()
                // rk_encoder 是指向 RkEncoder 对象的指针，startCode3() 用于检测起始码长度
                if (rk_encoder->startCode3(encodeData))
                    startCode = 3;  // 3 字节起始码
                else
                    startCode = 4;  // 4 字节起始码
                // 若存在回调且编码成功，则发送编码数据
                if (onEncodedDataCallback && frameSize) {  // 回调有效且帧大小非 0
                    // 回调只传递有效码流数据，跳过起始码字节
                    onEncodedDataCallback(std::vector<uint8_t>(encodeData + startCode, encodeData + frameSize));  // 复制并上报编码结果
                }
                m_in_buffer_list.erase(m_in_buffer_list.begin());  // 移除已处理的输入帧，保持列表滚动
            }
        } else if (ret == -1) {  // 读取摄像头失败或设备异常
            LOG(ERROR, "stop %s", strerror(errno));  // 记录错误日志，并输出系统错误信息
        }
    }
}

// 获取转码器配置信息的常量引用：用于读取当前配置
TransCoder::Config_t const &TransCoder::getConfig() const
{
    return config;  // 返回配置信息的常量引用，防止外部修改
}

// 设置编码后数据回调函数：用于处理编码完成的视频数据
void TransCoder::setOnEncoderDataCallback(std::function<void(std::vector<uint8_t> &&)> callback)
{
    onEncodedDataCallback = std::move(callback);  // 使用移动语义设置回调函数，提高效率
}
