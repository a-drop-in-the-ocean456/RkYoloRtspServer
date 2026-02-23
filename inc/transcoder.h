#ifndef TRANS_CODE_H
#define TRANS_CODE_H

#include <functional>
#include <atomic>
#include <string>
#include <vector>

#include "MThread.h"
#include "V4l2Device.h"
#include "V4l2Capture.h"
#include "RkEncoder.h"
#include "RkYolo.h"
#include "ThreadPool.h"

// MThread 是项目中定义的一个通用线程基类，提供标准的线程操作接口
// (位于 inc/MThread.h 和 src/MThread.cc 文件中)
// 继承 MThread 的原因：
// 1. 简化线程管理：MThread 封装了 std::thread 的创建、启动、停止和 join 等操作
// 2. 提供统一接口：所有需要线程化执行的类都可以继承 MThread 并实现 run() 纯虚函数
// 3. 资源安全管理：MThread 在析构函数中自动处理线程的停止和资源释放，避免内存泄漏
// 4. 状态管理：提供 isStoped() 等方法来检查线程执行状态
// TransCoder 类继承自 MThread，实现了视频转码和处理功能
class TransCoder : public MThread
{
public:
    // 配置结构体，包含所有与转码相关的参数
    typedef struct {
        int width;              // 视频宽度（像素）
        int height;             // 视频高度（像素）
        int fps;                // 帧率（帧/秒）
        int fix_qp;             // 固定量化参数（影响视频质量和编码效率）
        int rknn_thread;        // RKNN 线程数（用于并行处理）
        std::string device_name;// 摄像头设备路径（如 /dev/video0）
    } Config_t;

    // 构造函数，创建 TransCoder 实例
    TransCoder();
    // 析构函数，释放 TransCoder 实例资源
    ~TransCoder();
    // 初始化函数，配置和准备所有资源
    void init();

    // 运行函数，继承自 MThread，执行转码操作的主循环
    void run() override;
    // 设置编码后数据回调函数，用于处理编码完成的视频数据
    void setOnEncoderDataCallback(std::function<void(std::vector<uint8_t> &&)> callback);

    // 获取配置信息的常量引用，用于读取当前配置
    TransCoder::Config_t const &getConfig() const;

private:
    Config_t config;                              // 存储配置信息的成员变量

    V4l2Capture *capture;                        // V4L2 视频捕获设备指针
    uint8_t *yuv_buf;                            // YUV 格式视频数据缓冲区
    int yuv_size;                                // YUV 数据大小
    uint8_t *encodeData;                         // 编码后数据缓冲区
    int frameSize;                               // 编码后帧大小
    std::function<void(std::vector<uint8_t> &&)> onEncodedDataCallback; // 编码数据回调函数

    RkEncoder *rk_encoder;                       // RK 硬件编码器指针
    std::vector<RkYolo *> m_rkyolo_list;         // RKNN 实例列表，用于目标检测
    ThreadPool *m_pool;                          // 线程池指针，用于并行处理
    int m_cur_yolo;                              // 当前使用的 RKNN 实例索引

    std::vector<std::vector<uint8_t>> m_in_buffer_list;   // 输入缓冲区列表，存储原始视频帧
    std::vector<std::vector<uint8_t>> m_out_buffer_list;  // 输出缓冲区列表，存储处理后的视频帧
};

#endif
