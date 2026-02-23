#include "RkEncoder.h"    // 引入 RkEncoder 类的头文件，定义编码器接口和数据结构
#include "log.h"          // 引入日志记录头文件，用于输出调试和错误信息
#include "rockchip/rk_mpi.h"  // 引入 Rockchip MPP 多媒体处理接口，提供编解码核心 API
#include <linux/videodev2.h>  // 引入 Linux V4L2 视频设备接口头文件，定义视频帧格式等
#include <unistd.h>           // 引入 Unix 标准库，提供 close() 等系统调用
#include <memory.h>           // 引入内存操作函数库，提供 memcpy() 等内存操作函数

// 定义内存对齐宏：确保 x 是 a 的整数倍
// 算法：((x + a - 1) & ~((a) - 1)) 
// 作用：将任意数值 x 对齐到 a 的倍数，用于内存地址或大小对齐优化
#define MPP_ALIGN(x, a) (((x) + (a) - 1) & ~((a) - 1))

// RkEncoder 构造函数
// 功能：接收编码参数，根据参数计算帧大小和内存步幅
// 参数：param - Encoder_Param_t 类型，包含编码配置参数（宽、高、格式、帧率、QP值等）
// 初始化列表：m_param(param) 表示将传入的 param 复制给类的成员变量 m_param
// 成员变量 m_param 在头文件中定义（inc/RkEncoder.h 第36行）：Encoder_Param_t m_param;
RkEncoder::RkEncoder(Encoder_Param_t param) :
    m_param(param)
{
    // 将水平步幅设置为与宽度相等（后续可能根据格式调整）
    // m_param 是类的私有成员变量（定义在头文件 inc/RkEncoder.h 第36行）
    // 来源：调用者传入的 param 参数通过初始化列表 m_param(param) 复制给成员变量
    // 现在 m_param 存储了所有编码配置信息
    m_param.hor_stride = m_param.width;
    // 将垂直步幅设置为与高度相等
    m_param.ver_stride = m_param.height;

    // 根据视频格式计算帧大小（内存缓冲区大小）
    // YUV420SP 和 YUV422SP 格式：每个像素 2 字节（Y 分量 + UV 分量交替存储）
    if (m_param.fmt <= MPP_FMT_YUV422SP_VU) {
        // 水平步幅不变（已等于宽度）
        m_param.hor_stride;
        // 帧大小 = 宽 × 高 × 2（每个像素 2 字节）
        m_param.frame_size = m_param.hor_stride * m_param.ver_stride * 2;
    } 
    // YUV422 交错格式：每个像素也是 2 字节
    else if (m_param.fmt <= MPP_FMT_YUV422_VYUY) {
        // 水平步幅翻倍（YUV422 格式宽度方向采样更密集）
        m_param.hor_stride *= 2;
        // 帧大小 = 宽 × 高（因为 hor_stride 已经翻倍，不需要再乘 2）
        m_param.frame_size = m_param.hor_stride * m_param.ver_stride;
    } 
    // 其他格式（如 RGB、YUV444 等）：通常每个像素 3-4 字节
    else {
        // 帧大小 = 宽 × 高 × 4（适用于 32 位色深的格式）
        m_param.frame_size = m_param.hor_stride * m_param.ver_stride * 4;
    }
    
    // 输出帧大小日志，便于调试
    LOG(INFO, "frame_size %d", m_param.frame_size);
}

// RkEncoder 析构函数
// 功能：释放编码器占用的资源
// 注意事项：如果上下文句柄有效，先重置 MPP 编码器，然后销毁上下文
RkEncoder::~RkEncoder()
{
    // 检查编码器上下文是否存在
    if (m_contex) {
        // 通过 MPI 接口重置编码器状态
        // m_mpi 是 MPP API 接口指针（私有成员变量）
        // reset() 函数功能：清空编码器内部缓冲区，将编码器恢复到初始状态
        // 作用：在销毁编码器之前，确保所有待处理的帧都被处理或丢弃
        // 参数：m_contex - MPP 编码器上下文句柄
        // 返回值：0 表示成功
        // -> 是 指针访问成员函数 的运算符。
        m_mpi->reset(m_contex);
        // 销毁 MPP 编码器上下文，释放系统资源
        mpp_destroy(m_contex);
    }
}

// 编码器初始化函数
// 功能：创建 MPP 编码器实例，配置编码参数
// 返回值：0 表示成功，负数表示失败
int RkEncoder::init()
{
    MppEncCfg cfg;                 // 声明 MPP 编码配置句柄，用于设置编码参数
    MppCodingType type = MPP_VIDEO_CodingAVC;  // 设置编码类型为 H.264（AVC）
    int ret = 0;                   // 初始化返回值，用于存储各步骤的执行结果

    // 步骤1：创建 MPP 编码器上下文
    // 参数：&m_contex（输出上下文句柄）、&m_mpi（输出 MPI 接口指针）
    // 返回值：0 表示成功
    ret = mpp_create(&m_contex, &m_mpi);
    // 检查创建是否成功
    if (ret) {
        LOG(ERROR, "mpp create failed. error:%d", ret);  // 记录错误日志
        return -1;  // 返回失败
    }

    // 步骤2：初始化 MPP 编码器
    // 参数：m_contex（上下文句柄）、MPP_CTX_ENC（编码模式）、type（H.264 编码）
    // 返回值：0 表示成功
    ret = mpp_init(m_contex, MPP_CTX_ENC, type);
    // 检查初始化是否成功
    if (ret) {
        LOG(ERROR, "mpp init failed. error:%d", ret);  // 记录错误日志
        return -1;  // 返回失败
    }

    // 步骤3：创建编码配置对象
    ret = mpp_enc_cfg_init(&cfg);  // 初始化编码配置句柄
    // 检查配置对象创建是否成功
    if (ret || !cfg) {
        LOG(ERROR, "mpp_enc_cfg_init failed error:%d", ret);  // 记录错误日志
        return -1;  // 返回失败
    }

    // 步骤4：分配帧缓冲区
    // 功能：从 MPP 内存池获取一个大小为 frame_size 的缓冲区
    // 参数：NULL（使用默认内存池）、&m_buffer（输出缓冲区句柄）、m_param.frame_size（缓冲区大小）
    mpp_buffer_get(NULL, &m_buffer, m_param.frame_size);

    // 步骤5：配置帧率参数
    // fps_in_flex/fps_out_flex：帧率是否灵活（0 = 固定）
    mpp_enc_cfg_set_s32(cfg, "rc:fps_in_flex", 0);
    // fps_in_num/fps_in_denom：输入帧率（分子/分母），如 30/1 = 30fps
    mpp_enc_cfg_set_s32(cfg, "rc:fps_in_num", m_param.fps);
    mpp_enc_cfg_set_s32(cfg, "rc:fps_in_denom", 1);
    // fps_out_num/fps_out_denom：输出帧率（通常与输入相同）
    mpp_enc_cfg_set_s32(cfg, "rc:fps_out_flex", 0);
    mpp_enc_cfg_set_s32(cfg, "rc:fps_out_num", m_param.fps);
    mpp_enc_cfg_set_s32(cfg, "rc:fps_out_denom", 1);

    // 步骤6：配置输入视频参数
    // prep:width/height：视频帧的宽和高
    mpp_enc_cfg_set_s32(cfg, "prep:width", m_param.width);
    mpp_enc_cfg_set_s32(cfg, "prep:height", m_param.height);
    // prep:hor_stride/ver_stride：内存步幅，用于内存对齐
    mpp_enc_cfg_set_s32(cfg, "prep:hor_stride", m_param.hor_stride);
    mpp_enc_cfg_set_s32(cfg, "prep:ver_stride", m_param.ver_stride);
    // prep:format：视频帧格式（如 YUV420P、NV12）
    mpp_enc_cfg_set_s32(cfg, "prep:format", m_param.fmt);

    // 步骤7：配置码率控制模式为固定 QP
    // RC_FIXQP：固定量化参数模式，不动态调整码率
    mpp_enc_cfg_set_s32(cfg, "rc:mode", MPP_ENC_RC_MODE_FIXQP);
    // 配置 QP 值（量化参数，范围 0-51，值越小质量越高）
    mpp_enc_cfg_set_s32(cfg, "rc:qp_init", m_param.fix_qp);  // 初始 QP
    mpp_enc_cfg_set_s32(cfg, "rc:qp_max", m_param.fix_qp);   // 最大 QP
    mpp_enc_cfg_set_s32(cfg, "rc:qp_min", m_param.fix_qp);   // 最小 QP
    // I帧（关键帧）的 QP 设置
    mpp_enc_cfg_set_s32(cfg, "rc:qp_max_i", m_param.fix_qp);
    mpp_enc_cfg_set_s32(cfg, "rc:qp_min_i", m_param.fix_qp);
    // IP 帧之间的 QP 差异（0 表示不调整）
    mpp_enc_cfg_set_s32(cfg, "rc:qp_ip", 0);
    // 进一步的 I/P 帧 QP 范围限制
    mpp_enc_cfg_set_s32(cfg, "rc:fqp_min_i", m_param.fix_qp);
    mpp_enc_cfg_set_s32(cfg, "rc:fqp_max_i", m_param.fix_qp);
    mpp_enc_cfg_set_s32(cfg, "rc:fqp_min_p", m_param.fix_qp);
    mpp_enc_cfg_set_s32(cfg, "rc:fqp_max_p", m_param.fix_qp);

    // 步骤8：配置 H.264 编码参数
    // h264:profile：编码 Profile，100 = High Profile
    mpp_enc_cfg_set_s32(cfg, "h264:profile", 100);
    /*
     * H.264 level_idc 参数说明：
     * 指定编码的复杂度和支持的特性，影响解码器的要求
     * 10/11/12/13 - QCIF/CIF 分辨率，低帧率
     * 20/21/22    - CIF 分辨率，中等帧率
     * 30/31/32    - 720p 分辨率
     * 40/41/42    - 1080p 分辨率
     * 50/51/52    - 4K 分辨率
     */
    mpp_enc_cfg_set_s32(cfg, "h264:level", 40);  // 设置为 Level 4.0，支持 1080p@30fps
    mpp_enc_cfg_set_s32(cfg, "h264:cabac_en", 1);  // 启用 CABAC 熵编码（节省码率）
    mpp_enc_cfg_set_s32(cfg, "h264:cabac_idc", 0);  // CABAC 模型索引
    mpp_enc_cfg_set_s32(cfg, "h264:trans8x8", 1);  // 启用 8x8 变换矩阵（High Profile 特性）

    // 步骤9：将配置应用到编码器
    // 使用 MPI 控制接口发送配置参数
    ret = m_mpi->control(m_contex, MPP_ENC_SET_CFG, cfg);
    // 检查配置是否应用成功
    if (ret) {
        LOG(ERROR, "mpi control MPP_ENC_SET_CFG failed error:%d", ret);  // 记录错误日志
        mpp_enc_cfg_deinit(cfg);  // 销毁配置对象
        return -1;  // 返回失败
    }

    // 步骤10：销毁配置对象（可选，MPP 内部会处理）
    mpp_dec_cfg_deinit(cfg);
    return ret;  // 返回成功（0）
}

// 视频帧编码函数
// 功能：将原始 YUV 视频帧编码为 H.264/H.265 压缩码流
// 参数：
//   inbuf - 输入原始视频帧数据（YUV 格式）
//   insize - 输入数据大小（字节数）
//   outbuf - 输出编码后的码流数据缓冲区
// 返回值：输出码流的长度（字节数），负数表示失败
int RkEncoder::encode(void *inbuf, int insize, uint8_t *outbuf)
{
    int ret = 0;  // 初始化返回值

    // 步骤1：初始化 MPP 帧对象
    // 功能：为视频帧分配内存并初始化
    // 参数：&m_frame（输出帧句柄）
    // 返回值：0 表示成功
    ret = mpp_frame_init(&m_frame);
    // 检查初始化是否成功
    if (ret) {
        LOG(ERROR, "mpp_frame_init failed\n");  // 记录错误日志
        return -1;  // 返回失败
    }

    // 步骤2：配置帧参数
    mpp_frame_set_width(m_frame, m_param.width);       // 设置帧宽度
    mpp_frame_set_height(m_frame, m_param.height);  // 设置帧高度
    mpp_frame_set_hor_stride(m_frame, m_param.hor_stride);  // 设置水平步幅
    mpp_frame_set_ver_stride(m_frame, m_param.ver_stride);  // 设置垂直步幅
    mpp_frame_set_fmt(m_frame, m_param.fmt);         // 设置帧格式
    mpp_frame_set_eos(m_frame, 1);                   // 设置 EOS（帧结束）标志
    // 将预分配的缓冲区绑定到帧对象
    mpp_frame_set_buffer(m_frame, m_buffer);

    // 记录输入数据大小日志
    LOG(INFO, "insize %d", insize);

    // 步骤3：将输入数据复制到 MPP 缓冲区
    // 功能：将用户提供的原始帧数据复制到 MPP 预分配的帧缓冲区
    // mpp_buffer_get_ptr() 获取缓冲区的内存指针
    memcpy(mpp_buffer_get_ptr(m_buffer), inbuf, insize);

    // 步骤4：发送帧到编码器
    // 功能：将配置好的帧对象提交给 MPP 编码器进行编码
    // 参数：m_contex（编码器上下文）、m_frame（帧句柄）
    ret = m_mpi->encode_put_frame(m_contex, m_frame);
    // 检查是否发送成功
    if (ret) {
        LOG(ERROR, "encoder put frame failed error:%d", ret);  // 记录错误日志
        return -1;  // 返回失败
    }

    // 步骤5：从编码器获取编码后的码流数据包
    // 功能：从编码器输出队列中取出一个编码完成的 packet
    // 参数：m_contex（上下文）、&m_packet（输出 packet 句柄）
    ret = m_mpi->encode_get_packet(m_contex, &m_packet);
    // 检查是否获取成功
    if (ret) {
        LOG(ERROR, "encoder get packet failed error:%d", ret);  // 记录错误日志
        return -1;  // 返回失败
    }

    // 步骤6：获取编码器的头信息（如 SPS/PPS）
    // SPS（序列参数集）和 PPS（图像参数集）是 H.264/H.265 码流必需的头部信息
    MppPacket m_extra_info = NULL;  // 初始化头信息包为 NULL
    MppBuffer buffer = NULL;       // 初始化缓冲区为 NULL
    size_t size = 1024;            // 设置头信息缓冲区大小为 1KB

    // 从 MPP 内存池分配缓冲区
    mpp_buffer_get(NULL, &buffer, size);
    // 使用缓冲区初始化 packet 对象
    mpp_packet_init_with_buffer(&m_extra_info, buffer);
    // 设置 packet 的数据长度为 0（稍后由编码器填充）
    mpp_packet_set_length(m_extra_info, 0);
    
    // 发送控制命令，获取编码头信息
    ret = m_mpi->control(m_contex, MPP_ENC_GET_HDR_SYNC, m_extra_info);
    // 检查命令执行是否成功
    if (ret) {
        LOG(ERROR, "mpi control enc get header sync failed");  // 记录错误日志
        mpp_packet_deinit(&m_extra_info);  // 销毁头信息 packet
        if (buffer)  // 如果缓冲区存在
            mpp_buffer_put(buffer);       // 释放缓冲区
        return -1;  // 返回失败
    }

    // 步骤7：复制头信息到输出缓冲区
    // 获取头信息的内存指针和数据长度
    void *ptr_extra_info = mpp_packet_get_data(m_extra_info);
    size_t len_extra_info = mpp_packet_get_length(m_extra_info);
    // 将头信息复制到输出缓冲区开头
    memcpy(outbuf, ptr_extra_info, len_extra_info);

    // 销毁头信息 packet 和缓冲区（不再需要）
    mpp_packet_deinit(&m_extra_info);
    if (buffer)
        mpp_buffer_put(buffer);

    // 步骤8：复制编码后的视频数据到输出缓冲区
    // 获取视频数据 packet 的内存指针和数据长度
    void *ptr_video_data = mpp_packet_get_data(m_packet);
    size_t len_video_data = mpp_packet_get_length(m_packet);
    // 将视频数据复制到输出缓冲区（接在头信息后面）
    memcpy(outbuf + len_extra_info, ptr_video_data, len_video_data);
    // 销毁视频数据 packet（重要：释放 MPP 内部资源）
    mpp_packet_deinit(&m_packet);

    // 计算总输出长度 = 头信息长度 + 视频数据长度
    size_t len = len_extra_info + len_video_data;
    return len;  // 返回总长度
}

// 检测 3 字节起始码函数
// 功能：检查编码数据是否使用 H.264/H.265 的 3 字节起始码 (0x00 0x00 0x01)
// 参数：buf - 编码后的数据缓冲区
// 返回值：1 表示是 3 字节起始码，0 表示不是
int RkEncoder::startCode3(uint8_t *buf)
{
    // 检查前 3 个字节是否为 0x00 0x00 0x01
    if (buf[0] == 0 && buf[1] == 0 && buf[2] == 1)
        return 1;  // 是 3 字节起始码
    else
        return 0;  // 不是
}

// 检测 4 字节起始码函数
// 功能：检查编码数据是否使用 H.264/H.265 的 4 字节起始码 (0x00 0x00 0x00 0x01)
// 参数：buf - 编码后的数据缓冲区
// 返回值：1 表示是 4 字节起始码，0 表示不是
int RkEncoder::startCode4(uint8_t *buf)
{
    // 检查前 4 个字节是否为 0x00 0x00 0x00 0x01
    if (buf[0] == 0 && buf[1] == 0 && buf[2] == 0 && buf[3] == 1)
        return 1;  // 是 4 字节起始码
    else
        return 0;  // 不是
}
