/*
 * RkYolo.h
 * RKNN 模型推理类定义
 * 该类封装了 Rockchip NPU 的使用，提供 YOLOv5 模型的加载、初始化和推理功能
 */

#ifndef RK_YOLO_H
#define TK_YOLO_H

#include "rknn_api.h"  // 包含 Rockchip NPU 编程接口头文件
#include <string>      // 包含字符串处理头文件

// RkYolo 类：封装 RKNN 模型的加载、初始化和推理功能
class RkYolo
{
    // 模型配置结构体，存储 YOLOv5 模型的参数信息
    typedef struct {
        int model_channel;       // 模型输入通道数（通常为 3，RGB 格式）
        int model_width;         // 模型输入宽度（如 640 像素）
        int model_height;        // 模型输入高度（如 640 像素）
        std::string model_path;  // 模型文件路径（.rknn 文件）
    } Config_t;

public:
    // 构造函数：创建 RkYolo 实例
    RkYolo();
    
    // 析构函数：释放 RkYolo 实例资源
    ~RkYolo();

    // 初始化函数：加载模型并配置 NPU 核心绑定
    // 参数 mask: RKNN 核心掩码，指定使用哪个 NPU 核心
    // 返回值: 0 表示成功，负数表示错误
    int Init(rknn_core_mask mask);
    
    // 推理函数：执行 YOLOv5 模型推理
    // 参数 width: 输入图像宽度
    // 参数 height: 输入图像高度
    // 返回值: 0 表示成功，负数表示错误
    int Inference(int width, int height);
    
    // 设置输入输出缓冲区函数
    // 参数 inbuf: 输入图像数据指针（原始摄像头数据）
    // 参数 out_buf: 输出图像数据指针（处理后的图像）
    void SetBuffers(uint8_t *inbuf, uint8_t *out_buf)
    {
        m_inbuf = inbuf;    // 保存输入缓冲区指针
        m_outbuf = out_buf; // 保存输出缓冲区指针
    }

private:
    rknn_context m_rknn_ctx;                // RKNN 上下文句柄，用于管理 NPU 资源
    rknn_input_output_num m_io_num;         // 输入输出张量数量
    rknn_tensor_attr *m_input_attrs;        // 输入张量属性数组
    rknn_tensor_attr *m_output_attrs;       // 输出张量属性数组
    rknn_sdk_version m_version;             // RKNN SDK 版本信息
    rknn_input m_input;                     // 输入张量数据结构
    uint8_t *m_model_data;                  // 模型文件数据指针

    uint8_t *m_inbuf;                       // 输入图像数据缓冲区指针（由 SetBuffers 设置）
    uint8_t *m_outbuf;                      // 输出图像数据缓冲区指针（由 SetBuffers 设置）

    Config_t m_config;                      // 模型配置参数
    rknn_core_mask m_core_mask;             // NPU 核心掩码，存储初始化时指定的核心绑定信息

    // 销毁函数：释放所有 RKNN 资源
    void Destroy();
};

#endif