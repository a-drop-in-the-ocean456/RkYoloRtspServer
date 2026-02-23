#ifndef RK_ENCODER_H    // 头文件保护宏：如果未定义 RK_ENCODER_H，则定义它，防止头文件被重复包含
#define RK_ENCODER_H

// 引入 Rockchip MPP 相关的头文件，提供视频编解码所需的 API 和数据类型定义
#include <bits/stdint-uintn.h>   // 标准整数类型定义，提供 uint8_t、uint32_t 等无符号整数类型
#include <rockchip/rk_mpi.h>    // Rockchip 多媒体处理接口（MPI）主头文件，包含编解码核心 API
#include <rockchip/rk_mpi_cmd.h>// Rockchip MPI 命令相关定义，用于配置编码参数
#include <rockchip/rk_type.h>   // Rockchip 基本数据类型定义
#include <rockchip/mpp_buffer.h>// MPP 缓冲区管理接口，用于分配和管理视频帧缓冲区
#include <rockchip/mpp_frame.h> // MPP 帧数据结构定义，用于处理视频帧（来自 Rockchip MPP SDK，安装在开发板系统目录）

// 定义编码器参数结构体，用于配置视频编码的各项参数
// 在 C++ 中，struct 和 class 在语法和功能上几乎完全相同，
// 主要区别是默认访问权限和默认继承方式不同：
// struct 默认 public，class 默认 private。
// 在工程实践中，struct 通常用于表示数据结构，
// class 用于表示具有封装和行为的对象。
// 这是 C 语言风格的 typedef struct 写法，结构体类型名必须写在最后，这是 C 语法规定。
typedef struct
{
    // 定义一个变量 fmt，它的类型是 MppFrameFormat（视频帧格式枚举类型）。
    MppFrameFormat fmt;          // 视频帧格式（如 YUV420P、NV12 等），指定输入图像的色彩空间
                              // MppFrameFormat 是 Rockchip MPP 框架定义的数据类型，来自头文件 rockchip/mpp_frame.h
    int width;                  // 视频帧宽度（像素），如 640、1280 等
    int height;                 // 视频帧高度（像素），如 480、720 等
    int hor_stride;             // 水平步幅（字节），用于内存对齐，通常大于等于宽度
    int ver_stride;             // 垂直步幅（字节），用于内存对齐，通常大于等于高度
    int frame_size;             // 帧大小（字节），计算公式：width × height × 每个像素字节数
    int fps;                    // 帧率（帧/秒），如 30 表示每秒编码 30 帧
    int fix_qp;                 // 固定量化参数（QP 值），范围 0-51，值越小质量越高码率越大
} Encoder_Param_t;  // Encoder_Param_t 是这个 struct 的别名（typedef），这样就可以直接用 Encoder_Param_t 而不用写 struct Encoder_Param_t

// RkEncoder 类：封装 Rockchip 硬件视频编码器的操作
class RkEncoder
{
public:  // 公有成员：外部代码可以访问
    // RkEncoder 构造函数：创建编码器实例并初始化参数
    // 参数：Encoder_Param_t param - 编码器配置参数结构体
    // 
    // Encoder_Param_t 结构体包含以下字段：
    //   - fmt:       MppFrameFormat 类型，视频帧格式（如 MPP_FMT_YUV420P）
    //   - width:     int 类型，视频帧宽度（像素），如 640、1280
    //   - height:    int 类型，视频帧高度（像素），如 480、720
    //   - hor_stride: int 类型，水平内存步幅（字节），用于内存对齐
    //   - ver_stride: int 类型，垂直内存步幅（字节），用于内存对齐
    //   - frame_size: int 类型，帧数据大小（字节），由构造函数计算
    //   - fps:      int 类型，帧率（帧/秒），如 30
    //   - fix_qp:   int 类型，固定量化参数（0-51），值越小质量越高
    //
    // 作用：将外部传入的配置参数保存到成员变量 m_param 中
    //       构造函数内部会计算 hor_stride、ver_stride 和 frame_size
    //
    // 使用示例（来自 src/transcoder.cc）：
    //   Encoder_Param_t encoder_param{mpp_fmt, 640, 480, 0, 0, 0, 30, 23};
    //   rk_encoder = new RkEncoder(encoder_param);
    // RkEncoder 类的构造函数，接收一个 Encoder_Param_t 类型的参数。
    // Encoder_Param_t	参数类型（结构体类型）； param	参数名
    RkEncoder(Encoder_Param_t param);  // 构造函数：创建编码器实例并初始化参数
    ~RkEncoder();                       // 析构函数：释放编码器占用的资源

    // 初始化编码器：创建编码通道，配置 MPP 编码器参数
    int init();
    // 执行视频编码：将原始视频帧编码为 H.264/H.265 压缩码流
    // 参数：inbuf（输入原始帧数据）、insize（输入数据大小）、outbuf（输出编码后数据）
    // 返回值：编码输出的字节数，0 或负数表示编码失败
    int encode(void *inbuf, int insize, uint8_t *outbuf);

    // 检测编码数据是否使用 3 字节起始码（0x000001），用于 H.264/H.265 码流解析
    // 参数：buf（编码后的数据缓冲区）
    // 返回值：非 0 表示是 3 字节起始码，0 表示不是
    int startCode3(uint8_t *buf);
    // 检测编码数据是否使用 4 字节起始码（0x00000001）
    // 参数：buf（编码后的数据缓冲区）
    // 返回值：非 0 表示是 4 字节起始码，0 表示不是
    int startCode4(uint8_t *buf);

private:  // 私有成员：仅类内部可访问，外部无法直接读写
    // =================== 编码器配置参数 ===================
    // 定义一个结构体变量 m_param，用来存储编码器的参数配置。在构建一个“视频编码器配置对象”。
    // 结构体实例化
    // 特点：只是数据集合。没有成员函数（C语言）。m_param 是“结构体变量”。
    Encoder_Param_t m_param;      // 成员变量：存储编码器配置参数（宽度、高度、格式、帧率、QP值等）
                                  // 在构造函数中初始化，由 init() 函数和 encode() 函数使用
                                  // 该变量保存了从外部传入的所有编码配置信息

    // =================== MPP 编码器核心资源 ===================
    MppCtx m_contex;              // 成员变量：MPP 编码器上下文句柄
                                  // 类型：MppCtx 是 Rockchip MPP 定义的句柄类型
                                  // 作用：标识一个 MPP 编码器实例，由 mpp_create() 创建
                                  // 用途：调用 m_mpi->encode_xxx() 系列函数时需要传入此句柄
                                  // 释放：在析构函数中通过 mpp_destroy() 释放

    MppApi *m_mpi;                // 成员变量：MPP API 接口指针
                                  // 类型：MppApi* 是指向 MPP API 结构体的指针
                                  // 作用：提供访问 MPP 编码功能的函数指针表（类似 C++ 的虚函数表）
                                  // 获取方式：由 mpp_create() 函数填充（传出参数）
                                  // 用途：调用 m_mpi->reset()、m_mpi->encode_put_frame() 等函数

    MppPacket m_packet = nullptr; // 成员变量：MPP 数据包句柄，用于存储编码输出的码流
                                  // 类型：MppPacket 句柄，指向编码后的 H.264/H.265 码流数据
                                  // 初始化：使用 C++11 的 = nullptr 语法初始化为空指针
                                  // 获取：由 m_mpi->encode_get_packet() 获取编码输出
                                  // 释放：使用 mpp_packet_deinit() 销毁，详见 src/RkEncoder.cc 第174行

    MppFrame m_frame = nullptr;   // 成员变量：MPP 帧句柄，用于管理输入视频帧
                                  // 类型：MppFrame 句柄，指向原始 YUV 视频帧数据
                                  // 初始化：使用 C++11 的 = nullptr 语法初始化为空指针
                                  // 创建：使用 mpp_frame_init() 创建，详见 src/RkEncoder.cc 第117行
                                  // 配置：使用 mpp_frame_set_xxx() 系列函数设置帧参数
                                  // 释放：MPP 内部管理，不需要手动销毁

    MppBuffer m_buffer = nullptr; // 成员变量：MPP 缓冲区句柄，用于存储原始帧数据
                                  // 类型：MppBuffer 句柄，是 MPP 内存管理的核心句柄
                                  // 初始化：使用 C++11 的 = nullptr 语法初始化为空指针
                                  // 获取：使用 mpp_buffer_get() 从 MPP 内存池分配，详见 src/RkEncoder.cc 第60行
                                  // 绑定：使用 mpp_frame_set_buffer() 绑定到帧对象
                                  // 释放：MPP 内存池自动管理，或手动调用 mpp_buffer_put()
};

#endif  // 结束头文件保护，条件编译结束
