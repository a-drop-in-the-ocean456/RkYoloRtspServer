/*
 * RkYolo.cc
 * RkYolo 类实现文件
 * 
 * =================== 功能概述 ===================
 * 本文件实现了 RkYolo 类，负责在 Rockchip NPU 上运行 YOLOv5 目标检测模型。
 * 主要功能包括：模型加载、NPU 推理、检测框后处理、结果绘制。
 * 
 * =================== 数据流程 ===================
 * 
 *     [YUYV 原始帧]
 *           │
 *           ▼
 *     [YUYV → RGB 转换]
 *           │
 *           ▼
 *     [尺寸调整（如需要）]
 *           │
 *           ▼
 *     [Rockchip NPU 推理]
 *           │
 *           ▼
 *     [后处理：NMS + 置信度过滤]
 *           │
 *           ▼
 *     [绘制检测框和标签]
 *           │
 *           ▼
 *     [RGB → YUV I420 转换]
 *           │
 *           ▼
 *     [输出到编码器]
 * 
 * =================== 核心类成员 ===================
 * 
 * | 成员变量 | 类型 | 说明 |
 * |---------|------|------|
 * | m_rknn_ctx | rknn_context | RKNN 上下文句柄，标识一个 NPU 推理会话 |
 * | m_input_attrs | rknn_tensor_attr* | 输入张量属性数组（维度、格式、量化参数等） |
 * | m_output_attrs | rknn_tensor_attr* | 输出张量属性数组 |
 * | m_config | Config_t | 模型配置（路径、输入尺寸、通道数等） |
 * | m_inbuf | void* | 输入缓冲区指针，指向待推理的原始图像数据 |
 * | m_outbuf | void* | 输出缓冲区指针，指向处理后的图像数据 |
 * | m_core_mask | rknn_core_mask | NPU 核心绑定掩码（RKNN_CORE_0 / RKNN_CORE_1 / RKNN_CORE_2） |
 * 
 * =================== 主要函数 ===================
 * 
 * | 函数 | 功能 | 返回值 |
 * |------|------|--------|
 * | Init(mask) | 加载 YOLOv5 模型，绑定 NPU 核心 | 0=成功，-1=失败 |
 * | Inference(in_width, in_height) | 执行目标检测推理 | 0=成功，-1=失败 |
 * | SetBuffers(inbuf, outbuf) | 设置输入输出缓冲区 | 无 |
 * | Destroy() | 释放所有 RKNN 资源 | 无 |
 * 
 * =================== 依赖库 ===================
 * 
 * | 库/头文件 | 用途 |
 * |----------|------|
 * | rknn_api.h | RKNN SDK API，模型推理核心接口 |
 * | RGA (im2d.h) | Rockchip 图形加速，用于图像缩放 |
 * | OpenCV | 颜色空间转换、图像绘制 |
 * | postprocess.h | YOLOv5 后处理（NMS、检测框解析） |
 * 
 * =================== NPU 核心绑定 ===================
 * 
 * Rockchip NPU 有多个核心（Core0、Core1、Core2），可通过 mask 绑定：
 * - RKNN_CORE_0 = 1 << 0 = 0b001
 * - RKNN_CORE_1 = 1 << 1 = 0b010  
 * - RKNN_CORE_2 = 1 << 2 = 0b100
 * - RKNN_CORE_0_1_2 = 0b111（绑定所有核心，自动负载均衡）
 * 
 * 在 transcoder.cc 中采用循环绑定策略：
 * - 线程0 → Core0
 * - 线程1 → Core1
 * - 线程2 → Core2
 * - 线程3 → Core0（循环）
 * 
 * =================== 推理流程详解 ===================
 * 
 * 步骤1：图像预处理
 *   - YUYV → RGB 颜色空间转换
 *   - 尺寸调整（如果摄像头尺寸 != 模型输入尺寸）
 *   - 使用 RGA 硬件加速缩放
 * 
 * 步骤2：设置输入
 *   - 配置输入张量参数（类型、格式、内存指针）
 *   - 调用 rknn_inputs_set() 绑定输入数据
 * 
 * 步骤3：NPU 推理
 *   - 调用 rknn_run() 执行模型推理
 *   - 调用 rknn_outputs_get() 获取推理结果
 * 
 * 步骤4：后处理
 *   - 解析模型输出（3个不同尺度的特征图）
 *   - 置信度过滤（BOX_THRESH）
 *   - 非极大值抑制（NMS_THRESH）
 *   - 坐标转换（从模型坐标 → 原始图像坐标）
 * 
 * 步骤5：结果绘制
 *   - 在 RGB 图像上绘制检测框
 *   - 添加类别标签和置信度
 * 
 * 步骤6：格式转换
 *   - RGB → YUV I420（编码器需要的格式）
 *   - 复制到输出缓冲区
 * 
 * =================== 关键配置参数 ===================
 * 
 * 来自配置文件 configs/config.ini：
 * - rknn:model_path = model/yolov5s.rknn（模型文件路径）
 * - video:width = 640（摄像头宽度）
 * - video:height = 480（摄像头高度）
 * 
 * YOLOv5 模型默认输入尺寸：640×640（可在模型转换时指定）
 * 
 * =================== 线程安全性 ===================
 * 
 * 每个 RkYolo 实例绑定固定的 NPU 核心，
 * 多个 RkYolo 实例可以并行运行在不同核心上。
 * 
 * 注意：一个 RkYolo 实例不能同时在多个线程中调用 Inference()。
 */

#include "RkYolo.h"          // 包含 RkYolo 类头文件
#include "INIReader.h"        // 包含 INI 配置文件读取器头文件
#include "postprocess.h"      // 包含 YOLOv5 后处理头文件
#include "log.h"              // 包含日志记录功能头文件
#include <rga.h>              // 包含 RGA 图像加速库头文件
#include <im2d.h>             // 包含 RGA 2D 图像操作头文件
#include <RgaUtils.h>         // 包含 RGA 工具函数头文件
#include <string.h>           // 包含字符串操作函数库
#include <opencv2/core/core.hpp>    // 包含 OpenCV 核心功能头文件
#include <opencv2/imgcodecs.hpp>    // 包含 OpenCV 图像编码解码头文件
#include <opencv2/imgproc.hpp>      // 包含 OpenCV 图像处理头文件

// 构造函数：创建 RkYolo 实例
RkYolo::RkYolo()
{
    // 空实现，初始化操作在 Init() 函数中完成
}

// 析构函数：释放 RkYolo 实例资源
RkYolo::~RkYolo()
{
    Destroy();  // 调用 Destroy() 函数释放资源
}

// 初始化函数：加载模型并配置 NPU 核心绑定
int RkYolo::Init(rknn_core_mask mask)
{
    int ret = -1;
    FILE *fp;

    // 读取配置文件中的模型路径
    INIReader ini("configs/config.ini");
    m_config.model_path = ini.Get("rknn", "model_path", "model/yolov5.rknn");

    // 打开模型文件
    fp = fopen(m_config.model_path.c_str(), "rb");

    // 获取模型文件大小
    fseek(fp, 0, SEEK_END);
    int size = ftell(fp);

    // 分配内存存储模型数据
    m_model_data = (uint8_t *)malloc(size);
    if (m_model_data == nullptr) {
        return -1;
    }

    // 重置文件指针到开头
    ret = fseek(fp, 0, SEEK_SET);
    if (ret < 0) {
        LOG(ERROR, "blob seek failure.");
        return -1;
    }

    // 读取模型数据到内存
    memset(m_model_data, 0, sizeof(m_model_data));
    ret = fread(m_model_data, 1, size, fp);
    if (ret < 0) {
        LOG(ERROR, "laod model failed");
        return -1;
    }

    // 初始化 RKNN 上下文
    ret = rknn_init(&m_rknn_ctx, m_model_data, size, 0, NULL);
    if (ret < 0) {
        LOG(ERROR, "rknn_init error ret=%d", ret);
        return -1;
    }

    // 绑定 NPU 核心
    m_core_mask = mask;
    ret = rknn_set_core_mask(m_rknn_ctx, m_core_mask);
    if (ret < 0) {
        LOG(ERROR, "rknn_init core error ret=%d\n", ret);
        return -1;
    }

    // 获取 RKNN SDK 版本信息
    ret = rknn_query(m_rknn_ctx, RKNN_QUERY_SDK_VERSION, &m_version, sizeof(rknn_sdk_version));
    if (ret < 0) {
        LOG(ERROR, "rknn query version failed.");
        return -1;
    }

    // 获取输入输出张量数量
    ret = rknn_query(m_rknn_ctx, RKNN_QUERY_IN_OUT_NUM, &m_io_num, sizeof(m_io_num));
    if (ret < 0) {
        LOG(ERROR, "rknn query io_num failed.");
        return -1;
    }

    // 获取输入张量属性
    m_input_attrs = new rknn_tensor_attr[m_io_num.n_input];
    memset(m_input_attrs, 0, sizeof(m_input_attrs));
    for (int i = 0; i < m_io_num.n_input; i++) {
        m_input_attrs[i].index = i;
        ret = rknn_query(m_rknn_ctx, RKNN_QUERY_INPUT_ATTR, &(m_input_attrs[i]), sizeof(rknn_tensor_attr));
        if (ret < 0) {
            LOG(ERROR, "rknn_init error ret=%d", ret);
            return -1;
        }
    }

    // 获取输出张量属性
    m_output_attrs = new rknn_tensor_attr[m_io_num.n_output];
    memset(m_output_attrs, 0, sizeof(m_output_attrs));
    for (int i = 0; i < m_io_num.n_output; i++) {
        m_output_attrs[i].index = i;
        ret = rknn_query(m_rknn_ctx, RKNN_QUERY_OUTPUT_ATTR, &(m_output_attrs[i]), sizeof(rknn_tensor_attr));
    }

    // 设置模型配置参数（输入尺寸和通道数）
    if (m_input_attrs[0].fmt == RKNN_TENSOR_NCHW) {
        LOG(NOTICE, "model is NCHW input fmt npu_core:%d", m_core_mask >> 1);
        m_config.model_channel = m_input_attrs[0].dims[1];
        m_config.model_height = m_input_attrs[0].dims[2];
        m_config.model_width = m_input_attrs[0].dims[3];
    } else {
        LOG(NOTICE, "model is NHWC input fmt npu_core:%d", m_core_mask >> 1);
        m_config.model_height = m_input_attrs[0].dims[1];
        m_config.model_width = m_input_attrs[0].dims[2];
        m_config.model_channel = m_input_attrs[0].dims[3];
    }

    // 配置输入张量参数
    m_input.index = 0;
    m_input.type = RKNN_TENSOR_UINT8;
    m_input.size = m_config.model_width * m_config.model_height * m_config.model_channel;
    m_input.fmt = RKNN_TENSOR_NHWC;
    m_input.pass_through = 0;

    return ret;
}

// 在图像上绘制带背景的文本
void drawTextWithBackground(cv::Mat &image, const std::string &text, cv::Point org, int fontFace, double fontScale, cv::Scalar textColor, cv::Scalar bgColor, int thickness)
{
    int baseline = 0;
    cv::Size textSize = cv::getTextSize(text, fontFace, fontScale, thickness, &baseline);
    baseline += thickness;
    cv::Rect textBgRect(org.x, org.y - textSize.height, textSize.width, textSize.height + baseline);
    cv::rectangle(image, textBgRect, bgColor, cv::FILLED);
    cv::putText(image, text, org, fontFace, fontScale, textColor, thickness);
}

// 推理函数：执行 YOLOv5 模型推理
int RkYolo::Inference(int in_width, int in_height)
{
    int ret = -1;
    // 将输入数据转换为 OpenCV 图像
    cv::Mat yuvImage(in_height, in_width, CV_8UC2, (void *)m_inbuf);
    cv::Mat ori_img;
    cvtColor(yuvImage, ori_img, cv::COLOR_YUV2RGB_YUY2); // 从 YUYV 格式转换为 RGB 格式

    // 初始化 RGA 上下文
    rga_buffer_t src;
    rga_buffer_t dst;
    memset(&src, 0, sizeof(src));
    memset(&dst, 0, sizeof(dst));
    im_rect src_rect;
    im_rect dst_rect;
    memset(&src_rect, 0, sizeof(src_rect));
    memset(&dst_rect, 0, sizeof(dst_rect));

    // 图像尺寸调整（如果输入尺寸与模型输入尺寸不符）
    void *resize_buf = nullptr;
    if (in_width != m_config.model_width || in_height != m_config.model_height) {
        resize_buf = malloc(m_config.model_width * m_config.model_height * m_config.model_channel);
        memset(resize_buf, 0x00, m_config.model_width * m_config.model_height * m_config.model_channel);

        src = wrapbuffer_virtualaddr((void *)ori_img.data, in_width, in_height, RK_FORMAT_RGB_888);
        dst = wrapbuffer_virtualaddr((void *)resize_buf, m_config.model_width, m_config.model_height, RK_FORMAT_RGB_888);
        ret = imcheck(src, dst, src_rect, dst_rect);
        if (IM_STATUS_NOERROR != ret) {
            LOG(ERROR, "%d, check error! %s", __LINE__, imStrError((IM_STATUS)ret));
            exit(-1);
        }
        IM_STATUS STATUS = imresize(src, dst);

        cv::Mat resize_img(cv::Size(m_config.model_width, m_config.model_height), CV_8UC3, resize_buf);
        m_input.buf = resize_buf;
    } else {
        m_input.buf = (void *)ori_img.data;
    }

    // 设置 RKNN 输入
    rknn_inputs_set(m_rknn_ctx, m_io_num.n_input, &m_input);

    // 执行 RKNN 推理
    rknn_output outputs[m_io_num.n_output];
    memset(outputs, 0, sizeof(outputs));
    for (int i = 0; i < m_io_num.n_output; i++)
        outputs[i].want_float = 0;
    ret = rknn_run(m_rknn_ctx, NULL);
    ret = rknn_outputs_get(m_rknn_ctx, m_io_num.n_output, outputs, NULL);

    // 后处理：解析模型输出，提取检测结果
    const float nms_threshold = NMS_THRESH;
    const float box_conf_threshold = BOX_THRESH;
    BOX_RECT pads;
    memset(&pads, 0, sizeof(BOX_RECT));
    float scale_w = (float)m_config.model_width / in_width;
    float scale_h = (float)m_config.model_height / in_height;

    detect_result_group_t detect_result_group;
    std::vector<float> out_scales;
    std::vector<int32_t> out_zps;
    for (int i = 0; i < m_io_num.n_output; ++i) {
        out_scales.push_back(m_output_attrs[i].scale);
        out_zps.push_back(m_output_attrs[i].zp);
    }
    post_process((int8_t *)outputs[0].buf, (int8_t *)outputs[1].buf, (int8_t *)outputs[2].buf, m_config.model_height, m_config.model_width,
                 box_conf_threshold, nms_threshold, pads, scale_w, scale_h, out_zps, out_scales, &detect_result_group);

    // 在图像上绘制检测框和标签
    char text[256];
    for (int i = 0; i < detect_result_group.count; i++) {
        detect_result_t *det_result = &(detect_result_group.results[i]);
        sprintf(text, "%s %.1f%%", det_result->name, det_result->prop * 100);
        int x1 = det_result->box.left;
        int y1 = det_result->box.top;
        int x2 = det_result->box.right;
        int y2 = det_result->box.bottom;
        cv::Rect rect(x1, y1, x2 - x1, y2 - y1);
        cv::Scalar color = cv::Scalar(0, 55, 218);
        cv::rectangle(ori_img, rect, color, 2);
        drawTextWithBackground(ori_img, text, cv::Point(x1 - 1, y1 - 6), cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(255, 255, 255), cv::Scalar(0, 55, 218, 0.5), 2);
    }

    // 调整图像尺寸回原始大小
    cv::Mat resized_img;
    resize(ori_img, resized_img, cv::Size(in_width, in_height));

    // 将 RGB 图像转换为 YUV I420 格式
    cv::Mat yuv_img;
    cv::cvtColor(resized_img, yuv_img, cv::COLOR_RGB2YUV_I420);

    // 复制处理后的图像数据到输出缓冲区
    memcpy(m_outbuf, yuv_img.data, in_width * in_height * 3 / 2);

    // 释放 RKNN 输出
    ret = rknn_outputs_release(m_rknn_ctx, m_io_num.n_output, outputs);

    // 释放临时内存
    if (resize_buf) {
        free(resize_buf);
    }
    return ret;
}

// 销毁函数：释放所有 RKNN 资源
void RkYolo::Destroy()
{
    rknn_destroy(m_rknn_ctx);        // 销毁 RKNN 上下文
    delete m_input_attrs;            // 释放输入属性数组
    delete m_output_attrs;           // 释放输出属性数组
    if (m_model_data)
        free(m_model_data);          // 释放模型数据内存
}
