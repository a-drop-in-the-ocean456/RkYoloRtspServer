# RkYoloRtspServer

适用于 Rockchip 3588 平台的轻量级 YOLOv5 目标检测 RTSP 服务器

## 项目概述

RkYoloRtspServer 是一个专门为 Rockchip RK3588 芯片设计的实时视频流服务器，结合了 YOLOv5 目标检测算法与 RTSP 视频传输技术。它支持 USB 摄像头输入、硬件加速 H.264 编码，并利用 RK3588 的 NPU（神经网络处理单元）进行高效的目标检测。

## 测试环境

- **硬件平台**：RK3588/RK3588s
- **操作系统**：Ubuntu 20.04
- **输入设备**：USB 摄像头（YUY2 格式）
- **编译器**：支持 C++14 标准的编译器

## 快速开始

### 1. 编译项目

```bash
# 1. 编译 MPP（多媒体处理平台）库
./scripts/build_mpp.sh

# 2. 创建构建目录
mkdir build && cd build

# 3. 配置 CMake
cmake ..

# 4. 编译项目（使用 4 个线程加速编译）
make -j4
```

### 2. 运行服务器

```bash
# 在 build 目录下运行
sudo ./RkYoloRtspServer
```

### 3. 访问视频流

使用支持 RTSP 协议的播放器（如 VLC）访问以下地址：

```
rtsp://<设备IP地址>:8554/unicast
```

## 配置说明

### 配置文件读取流程

```
main.cc [src/main.cc]
    │
    └─> INIReader configs("./configs/config.ini");
            │
            ├─> INIReader::INIReader() [src/INIReader.cc:9]
            │       │
            │       └─> ini_parse(filename.c_str(), ValueHandler, this) [src/INIReader.cc:11]
            │               │
            │               └─> ini_parse() [src/ini.c:243]
            │                       │
            │                       ├─> fopen(filename, "r")
            │                       │
            │                       └─> ini_parse_stream() [src/ini.c:84]
            │                               │
            │                               └─> 逐行读取INI文件
            │                                      识别 [section] 和 name=value
            │                                      调用 ValueHandler() 回调
            │                                              │
            │                                              └─> 存储到 _values map
            │
            └─> 解析完成，可通过以下方法获取配置值：
                    configs.GetString("server", "rtsp_port", "8554");
                    configs.GetInteger("rknn", "rknn_thread", 3);
                    configs.GetBoolean("server", "http_enable", false);
```

### 配置文件格式

配置文件位于 `configs/config.ini`，包含以下主要配置项：

```ini
[rknn]
; RKNN 模型路径（相对于可执行文件的位置）
model_path = model/yolov5m.rknn
; NPU 线程数（最大 6，过大可能无意义）
; 用途：
; 1. 控制创建的 RkYolo 实例数量
; 2. 控制线程池的大小
; 3. 每个线程绑定到不同的 NPU 核心（Core0, Core1, Core2 循环分配）
; 4. 每个线程独立处理视频帧，实现并行推理
; 推荐值：3 或 6（充分利用 RK3588 的 3 个 NPU 核心）
rknn_thread = 3

[log]
; 日志级别：NOTICE（通知）、INFO（信息）、ERROR（错误）
level = NOTICE

[video]
; 视频宽度
width = 640
; 视频高度
height = 480
; 帧率
fps = 30
; 固定量化参数（QP），影响视频质量与编码效率
fix_qp = 23
; 摄像头设备路径
device = /dev/video0

[server]
; RTSP 服务端口
rtsp_port = 8554
; 流名称（RTSP URL 的一部分）
stream_name = unicast
; 最大缓冲区大小
max_buf_size = 200000
; 最大数据包大小
max_packet_size  = 1500
; 是否启用 HTTP 服务
http_enable = false
; HTTP 服务端口（若启用）
http_port = 8000
; 视频码率（kbps）
bitrate = 1440
```

### INIReader API 说明

| 方法 | 说明 |
|------|------|
| `Get(section, name, default)` | 获取字符串值 |
| `GetString(section, name, default)` | 获取字符串值（空值返回默认值）|
| `GetInteger(section, name, default)` | 获取整数值 |
| `GetInteger64(section, name, default)` | 获取64位整数值 |
| `GetUnsigned(section, name, default)` | 获取无符号整数值 |
| `GetReal(section, name, default)` | 获取浮点数值 |
| `GetBoolean(section, name, default)` | 获取布尔值（支持 true/false, yes/no, 1/0）|
| `HasSection(section)` | 检查节是否存在 |
| `HasValue(section, name)` | 检查配置项是否存在 |
| `ParseError()` | 获取解析错误码 |

## 核心功能

### 1. 视频输入

- 支持 YUY2 格式的 USB 摄像头输入
- 可配置分辨率、帧率等参数
- 自动检测并初始化摄像头设备

### 2. 目标检测

- 集成 YOLOv5 目标检测算法
- 支持 RKNN（Rockchip Neural Network）模型
- 提供预训练模型：yolov5s、yolov5m
- 支持多线程 NPU 计算（最大 6 线程）
- 实时在视频帧上绘制检测框和标签

### 3. 视频编码

- 硬件加速 H.264 编码（使用 Rockchip MPP）
- 可配置码率和量化参数
- 高性能编码，减少 CPU 占用

### 4. RTSP 服务

- 基于 Live555 多媒体库
- 支持单播（Unicast）传输
- 可配置 RTSP 端口和流名称
- 支持同时处理多个视频流

### 5. 高性能特性

- 多线程架构，充分利用 RK3588 多核 CPU
- NPU 加速的目标检测
- 硬件加速的视频编码与处理
- 优化的内存管理与缓存策略

## 性能表现

### YOLOv5s 模型

### NPU 负载数据说明

| 线程数 | NPU 负载（Core0, Core1, Core2） |
|--------|--------------------------------|
| 1      | 38%, 0%, 0%                    |
| 2      | 25%, 26%, 0%                   |
| 3      | 16%, 17%, 17%                  |
| 4      | 23%, 13%, 13%                  |
| 5      | 20%, 20%, 10%                  |
| 6      | 16%, 17%, 17%                  |

**数据来源说明：**

上述 NPU 负载数据通过 Rockchip 提供的 **RKNN Toolkit 套件** 或系统监控工具（如 `npud`）实时监控获得。

**计算原理：**

1. **核心绑定策略**：每个 RKNN 实例绑定到一个 NPU 核心
   ```cpp
   // transcoder.cc 中的绑定逻辑
   rknn_core_mask mask = (rknn_core_mask)(1 << (i % 3));  // i=0→Core0, i=1→Core1, i=2→Core2, i=3→Core0...
   ```

2. **负载分配规则**：
   - 线程数 1-3：每个线程绑定不同核心，实现负载均衡
   - 线程数 4-6：部分核心会被多个线程共享使用

3. **负载百分比含义**：
   - 该核心被 NPU 推理任务占用的时间比例
   - 100% 表示核心满负荷运行
   - 0% 表示核心处于空闲状态

**观察方法：**

```bash
# 方法1：使用 rknn_monitor 工具（如果有安装）
rknn_monitor

# 方法2：查看系统日志中的 NPU 使用信息
adb shell dmesg | grep npu

# 方法3：通过 Rockchip 提供的 Python 工具查询
python3 -c "from rknn.api import rknnpy; rknnpy.get_core_load()"
```

**数据解读：**

- **3 线程 vs 6 线程**：负载分布相似，因为 RK3588 只有 3 个 NPU 核心
- **线程数 > 核心数**：多出的线程会复用已有核心，无法进一步提升性能
- **最佳配置**：3 线程（充分利用 3 个 NPU 核心，避免不必要的线程切换开销）

### YOLOv5m 模型

| 线程数 | NPU 负载（Core0, Core1, Core2） |
|--------|--------------------------------|
| 1      | 75%, 0%, 0%                    |
| 2      | 69%, 74%, 0%                   |
| 3      | 49%, 49%, 49%                  |
| 4      | 71%, 38%, 39%                  |
| 5      | 59%, 60%, 30%                  |
| 6      | 49%, 50%, 49%                  |

### 资源占用对比

- **空闲状态**：CPU 和内存占用极低
- **3 线程运行**：系统资源利用率适中
- **6 线程运行**：充分利用所有 NPU 核心

## 项目结构

```
RkYoloRtspServer/
├── cmake/              # CMake 配置文件
├── configs/            # 配置文件目录
│   └── config.ini      # 主配置文件
├── inc/                # 头文件目录
│   ├── CamFramedSource.h          # 视频源处理
│   ├── CamRTSPServer.h            # RTSP 服务器
│   ├── CamUnicastServerMediaSubsession.h  # 媒体会话管理
│   ├── ini.h           # INI 配置解析
│   ├── INIReader.h     # INI 文件读取器
│   ├── MThread.h       # 多线程支持
│   ├── postprocess.h   # 后处理函数
│   ├── RkEncoder.h     # 视频编码器
│   ├── RkYolo.h        # YOLO 检测
│   ├── ThreadPool.h    # 线程池
│   └── transcoder.h    # 视频转码器
├── model/              # 预训练模型
│   ├── coco_80_labels_list.txt    # 目标标签
│   ├── yolov5m.rknn    # YOLOv5m 模型
│   ├── yolov5s-640-640.rknn      # YOLOv5s 模型
│   └── yolov5s_relu.rknn         # YOLOv5s ReLU 版本
├── pic/                # 文档图片
├── scripts/            # 脚本文件
│   ├── build_mpp.sh    # MPP 编译脚本
│   └── performance.sh  # 性能测试脚本
├── src/                # 源代码目录
│   ├── CamFramedSource.cc        # 视频源实现
│   ├── CamRTSPServer.cc          # RTSP 服务器实现
│   ├── CamUnicastServerMediaSubsession.cc  # 媒体会话实现
│   ├── ini.c           # INI 解析实现
│   ├── INIReader.cc    # INI 读取器实现
│   ├── main.cc         # 主程序
│   ├── MThread.cc      # 线程实现
│   ├── postprocess.cc  # 后处理实现
│   ├── RkEncoder.cc    # 编码器实现
│   ├── RkYolo.cc       # YOLO 检测实现
│   └── transcoder.cc   # 转码器实现
├── thirdparty/         # 第三方库
│   ├── librknn_api/    # RKNN API
│   ├── libv4l2cc/      # V4L2 摄像头访问库
│   └── rga/            # Rockchip 图形加速库
├── CMakeLists.txt      # CMake 构建文件
└── README.md           # 英文说明文档
```

## 架构设计与推理流程

项目采用模块化设计，主要组件包括：

1. **视频源模块**：负责从摄像头读取视频帧
2. **转码模块**：处理视频帧格式转换和缩放
3. **检测模块**：使用 RKNN 模型进行目标检测
4. **编码模块**：将处理后的帧编码为 H.264
5. **RTSP 服务模块**：提供实时视频流服务

### 完整推理流程

#### 1. 初始化阶段

```
main() [src/main.cc]
    └─> CamRTSPServer::addTranscoder()
            └─> TransCoder::TransCoder() [src/transcoder.cc:10]
                    └─> TransCoder::init() [src/transcoder.cc:22]
                            ├─> 读取配置文件 config.ini
                            ├─> 初始化 V4L2 摄像头输入 [src/transcoder.cc:57]
                            │       │
                            │       │  V4L2 读取格式: YUY2 (YUYV)
                            │       │  - YUY2 是摄像头常见的输出格式，也称为 YUYV
                            │       │  - 数据排列: Y0 U0 Y1 V0 Y2 U1 Y3 V1 ...
                            │       │  - 每个像素占用 2 字节（Y 分量采样率 100%，UV 各 50%）
                            │       │
                            │       └─> V4L2（Video for Linux 2）是 Linux 系统中用于视频捕获的标准API
                            │               ├─> 支持多种视频输入设备（USB摄像头、CSI摄像头等）
                            │               ├─> 提供视频捕获、格式转换、参数设置等功能
                            │               └─> 本项目使用 libv4l2cc 库封装了 V4L2 API，简化了开发
                            ├─> 初始化 RK 硬件编码器 RkEncoder [src/transcoder.cc:71-72]
                            ├─> 初始化线程池 ThreadPool [src/transcoder.cc:89]
                            └─> 创建 RkYolo 实例列表（多线程检测）[src/transcoder.cc:92-96]
```

#### 2. 主循环阶段

```
TransCoder::run() [src/transcoder.cc:189]
    │
    ├─> [1. 超时设置]
    │       └─> tv.tv_sec = 1;  // 1秒超时
    │
    ├─> [2. 检查摄像头状态]
    │       └─> capture->isReadable(&tv)
    │               └─> 返回: 1=可读, 0=超时, -1=错误
    │
    ├─> [3. 读取原始帧]
    │       └─> capture->read() → YUYV原始帧数据
    │               └─> 存入 m_in_buffer_list[m_cur_yolo]
    │
    ├─> [4. 绑定缓冲区]
    │       └─> cur_yolo->SetBuffers()
    │               ├─> 输入: m_in_buffer_list[m_cur_yolo].data()
    │               └─> 输出: m_out_buffer_list[m_cur_yolo].data()
    │
    ├─> [5. 提交推理任务到线程池]
    │       └─> m_pool->enqueue(&RkYolo::Inference, cur_yolo, ...)
    │
    └─> [6. H.264 编码 & RTP推流]
            │
            │  说明：
            │  - RTSP (端口8554): 控制协议，负责建立连接、控制播放/暂停/停止
            │  - RTP: 传输协议，实际传输 H.264 视频数据到客户端
            │  RTSP 和 RTP 配合工作：RTSP 负责"遥控"，RTP 负责"送货"
            │
            └─> (仅当缓冲区积累到 rknn_thread 帧时执行)
                    └─> rk_encoder->encode() → H.264码流
                            └─> onEncodedDataCallback()
                                    └─> CamFramedSource::onEncodedData() [src/CamFramedSource.cc:136]
                                            │
                                            │  如何确认是 Live555:
                                            │  - envir().taskScheduler() 是 Live555 的 TaskScheduler API
                                            │  - createEventTrigger() 是 Live555 框架的异步事件机制
                                            │  - FramedSource 基类来自 Live555 库
                                            │  - 头文件: inc/CamFramedSource.h 第4-5行引入
                                            │  - CMake配置: CMakeLists.txt 第17行引入 cmake/live555.cmake
                                            └─> Live555 发送 RTP 包
                                            │
                                            │  RTP包发送流程：
                                            │  1. CamFramedSource::onEncodedData() 接收 H.264 编码数据
                                            │  2. triggerEvent() 触发 Live555 事件通知
                                            │  3. doGetNextFrame() 被调用获取帧数据
                                            │  4. deliverData() 拷贝数据到 Live555 缓冲区 (fTo)
                                            │  5. afterGetting() 通知 Live555 数据就绪
                                            │  6. Live555 封装 H.264 为 RTP 包
                                            │  7. 通过 RTP 协议发送给客户端，客户端通过 RTSP URL (rtsp://) 连接
```

#### 3. RKNN 推理详解（图像处理流程）

```
RkYolo::Inference() [src/RkYolo.cc:270]
    │
    ├─> [步骤1: YUYV → RGB 颜色空间转换] ←────────┐
    │       └─> cv::cvtColor(yuvImage, ori_img, COLOR_YUV2RGB_YUY2)  NPU 推理前
    │               └─> YUYV (Y0 U0 Y1 V0 ...) → RGB (R0 G0 B0 ...)    │
    │                                                           │
    ├─> [步骤2: 初始化 RGA 上下文]                               │
    │       └─> rga_buffer_t src, dst;                          │
    │               └─> 准备图像缩放所需的源/目标缓冲区          │
    │                                                           │
    ├─> [步骤3: 图像尺寸调整 (如果需要)]                        │
    │       ┌──────────────────────────────────────────┐         │
    │       │  if (in_width != model_width ||         │         │
    │       │      in_height != model_height)         │         │
    │       └──────────────────────────────────────────┘         │
    │               │                                             │
    │               ├─> TRUE: 使用 RGA 硬件加速缩放              │
    │               │       └─> imresize(src, dst)              │
    │               │               └─> YUYV(640x480) → RGB(640x640)   │
    │               │                                             │
    │               └─> FALSE: 直接使用原始图像                  │
    │                                                           │
    ├─> [步骤4: 设置 RKNN 输入张量]                            │
    │       └─> rknn_inputs_set(ctx, n_input, &input)          │
    │               └─> 配置输入类型、格式、内存指针              │
    │                                                           │
    ├─> [步骤5: NPU 推理]                                      │
    │       ├─> rknn_run(ctx, NULL)  // 执行推理               │
    │       └─> rknn_outputs_get(ctx, n_output, outputs)  // 获取输出  │
    │                                                           │
    ├─> [步骤6: 后处理]                                        │
    │       └─> post_process() [src/postprocess.cc]            │
    │               ├─> 解析模型输出（3个特征图）                │
    │               ├─> 置信度过滤 (BOX_THRESH)                 │
    │               ├─> 非极大值抑制 (NMS)                       │
    │               └─> 坐标转换 (模型坐标 → 原始图像坐标)       │
    │                                                           │
    ├─> [步骤7: 绘制检测框]                                    │
    │       └─> cv::rectangle() + drawTextWithBackground()    │
    │               ├─> 绘制目标检测框                          │
    │               └─> 添加类别标签和置信度                     │
    │                                                           │
    ├─> [步骤8: RGB → YUV I420 转换] ←─────────────────────────┤
    │       └─> cv::cvtColor(ori_img, yuv_img, COLOR_RGB2YUV_I420)  H.264 编码前
    │               └─> RGB → YUV I420 (编码器所需格式)         │
    │                                                           │
    └─> [步骤9: 拷贝到输出缓冲区]                              │
            └─> memcpy(outbuf, yuv_img.data, ...)             │
                    └─> 返回编码器进行 H.264 编码 ─────────────┘
```

#### 4. CamFramedSource 详解

```
[摄像头] --YUYV--> [TransCoder] --YUYV--> [RkYolo] --RGB--> [YUV I420]--> [RkEncoder]
  │                                                              │
  │                   │ 目标检测 (绘制检测框)                     │
  │                   │ (在 RkYolo 内部完成)                     │
  │                   │                                          │
  │                   │ RkYolo 内部: YUYV → RGB (推理)           │
  │                   │               RGB → YUV I420 (输出)     │
  │                   │                                          │
  │                   ↓                                          │
  │                                                              │
  ▼                                                              ▼
                                                     [H.264 编码帧]
                                                               │
                                                               ▼
                                                     [CamFramedSource]
                                                               │
                                                               ▼
                                                     [Live555 RTP]
                                                               │
                                                               ▼
                                                     [VLC 客户端]
                                                    (带检测框的视频)
```

**是的，视频先做目标检测，然后再推流到客户端。**

### 数据流说明 ( TransCoder / RkYolo / RkEncoder )

```
[摄像头] --YUYV--> [TransCoder] --YUYV--> [RkYolo] --RGB--> [YUV I420]--> [RkEncoder] --H.264--> [CamFramedSource] --RTP--> [VLC]
  │                      │                               │
  │                      │ TransCoder:                 │ RkEncoder:
  │                      │ 1. V4L2 读取摄像头           │ YUV I420 → H.264
  │                      │ 2. 存入输入缓冲区            │
  │                      │ 3. 绑定输入/输出缓冲区       │
  │                      │ 4. 提交任务到线程池          │
  │                      │ 5. 输出 YUYV 帧给 RkYolo ────┼──→ 编码
  │                      │                               │
  │                      │ RkYolo 内部:                 │
  │                      │ 1. YUYV → RGB                │
  │                      │ 2. NPU 推理 (检测)           │
  │                      │ 3. 绘制检测框                │
  │                      │ 4. RGB → YUV I420            │
  │                      ↓                               ↓
```

**注意**：RkYolo 的输入是 **YUYV** 格式（来自 TransCoder），不是 RGB。

### RkYolo 为什么要回流到编码器？

**就是为了把检测框画在图像上！**

```
1. 摄像头 → YUYV 原始帧
            ↓
2. TransCoder → 读取帧
            ↓
3. RkYolo → 
   - YUYV → RGB (颜色转换)
   - NPU 推理 (检测物体位置)
   - 在图像上绘制检测框 (bounding boxes + 标签)
   - RGB → YUV I420 (颜色转换)
            ↓
4. RkEncoder → H.264 编码 (带检测框的视频) ← YUV I420 不能直接播放，需要编码成 H.264
            ↓
5. Live555 → RTP 推流
            ↓
6. VLC 客户端 → 看到带检测框的视频
```

**关键点**：
- YUV I420 是原始视频数据，VLC 无法直接播放
- RkEncoder 将 YUV I420 编码成 H.264（VLC 可播放的格式）
- 画框在编码之前，这样客户端看到的视频就带了检测框

RkYolo 内部处理流程：
1. 接收 YUYV 原始数据
2. 内部使用 `cv::cvtColor()` 将 YUYV 转换为 RGB（用于 NPU 推理）
3. 推理完成后，再将 RGB 转换回 YUV I420（用于编码器）

### YUYV / YUV / YUV I420 的区别

这三种都是 **YUV 颜色空间**的不同存储格式：

| 格式 | 别名 | 数据排列 | 每个像素字节 | 本项目用途 |
|------|------|----------|-------------|------------|
| **YUYV** | YUY2, YVYU | Y0 U0 Y1 V0 Y2 U1 Y3 V1 ... | 2 字节 | 摄像头输出 |
| **YUV** | NV12 | Y平面 + UV平面 (交错) | 1.5 字节 | RKNN NPU 输入 |
| **YUV I420** | I420, YV12 | Y平面 + U平面 + V平面 (平面) | 1.5 字节 | H.264 编码器 |

#### YUYV (YUY2)
- **特点**: 打包格式 (Packed)，Y、U、V 交替存储
- **数据**: Y0 U0 Y1 V0 Y2 U1 Y3 V1 ...
- **优点**: 简单直观，摄像头常用
- **本项目用途**: V4L2 摄像头输出格式

#### YUV (NV12)
- **特点**: 半平面格式 (Semi-Planar)，Y 平面单独，UV 交错
- **数据**: YYYYY... (Y平面) + UVUV... (UV 交错)
- **优点**: 比打包格式节省 25% 空间
- **本项目用途**: RKNN 模型输入格式

#### YUV I420 (YV12)
- **特点**: 平面格式 (Planar)，Y、U、V 完全分开
- **数据**: YYYYY... (Y平面) + UUUU... (U平面) + VVVV... (V平面)
- **优点**: 编码器友好，内存连续
- **本项目用途**: MPP 硬件编码器输入格式

#### 转换流程

```
摄像头 (YUYV)
    │
    │ cv::cvtColor (YUY2 → RGB)
    ▼
RkYolo (RGB)
    │
    │ cv::cvtColor (RGB → YUV I420)
    ▼
RkEncoder (YUV I420) → H.264
```

### 处理流程说明

| 步骤 | 组件 | 说明 |
|------|------|------|
| 1 | 摄像头 | 采集 YUYV 原始帧 |
| 2 | TransCoder | 读取视频帧 |
| 3 | RkYolo | **目标检测**，在图像上绘制检测框和标签 |
| 4 | RkEncoder | H.264 硬件编码 |
| 5 | CamFramedSource | Live555 RTP 推流 |
| 6 | VLC 客户端 | 显示**带检测框**的视频 |

**CamFramedSource 关键机制：**

| 机制 | 说明 |
|------|------|
| **事件触发** | 使用 `createEventTrigger()` 创建异步通知机制 |
| **双缓冲队列** | `encodedDataBuffer` 存储待发送的编码帧队列 |
| **线程安全** | 使用 `encodedDataMutex` 互斥锁保护缓冲区 |
| **帧投递** | `deliverData()` 拷贝数据到 Live555 的 `fTo` 缓冲区 |

#### 3. 关键技术细节

##### 线程管理与并行处理

```cpp
// 线程池创建 [src/transcoder.cc:89]
m_pool = new ThreadPool(config.rknn_thread);

// RkYolo 实例创建与核心绑定 [src/transcoder.cc:92-96]
for (int i = 0; i < config.rknn_thread; i++) {
    RkYolo *rkyolo = new RkYolo();
    // 初始化 RKNN 实例，将其绑定到特定的 NPU 核心
    // rknn_core_mask 类型说明：
    // - 这是 RKNN API 中定义的枚举类型，用于指定 NPU 核心掩码
    // - 每个位代表一个 NPU 核心：0x1 (Core0), 0x2 (Core1), 0x4 (Core2)
    // - (1 << (i % 3)) 计算说明：
    //   - i % 3 确保索引在 0-2 范围内循环
    //   - 左移操作将 1 移动到对应位位置，形成核心掩码
    // - 核心分配策略：循环分配到 Core0、Core1、Core2，实现负载均衡
    rkyolo->Init((rknn_core_mask)(1 << (i % 3)));
    m_rkyolo_list.push_back(rkyolo);
}

// 线程与NPU核心的对应关系
// 项目采用"每个RKNN实例绑定到一个NPU核心"的设计思路：
// 1. 每个RkYolo实例在初始化时通过rknn_core_mask绑定到特定的NPU核心
// 2. 线程池中的工作线程负责调用RkYolo实例的Inference方法
// 3. 线程调度由操作系统负责，但NPU核心的绑定确保了计算任务的亲和性
// 4. 当config.rknn_thread > 3时，会出现多个线程共享同一NPU核心的情况
// 5. 核心绑定提高了NPU计算的缓存命中率，从而提升整体性能

// 每个核心处理的任务类型
// - Core0：处理第0、3、6...个RKNN实例的推理任务
// - Core1：处理第1、4、7...个RKNN实例的推理任务
// - Core2：处理第2、5、8...个RKNN实例的推理任务
// 所有任务都是相同的YOLOv5目标检测工作，包括：
// 1. 图像预处理（格式转换、Resize、归一化）
// 2. 神经网络推理（NPU加速）
// 3. 后处理（NMS、检测框绘制）

// m_cur_yolo变量作用说明
// 定义位置：[src/transcoder.cc:97]
// 类型：int
// 主要作用：
// 1. **RKNN实例轮询索引**：在多线程检测中，用于循环选择下一个要使用的RkYolo实例
// 2. **输入输出缓冲区映射**：确保每个RkYolo实例的输入和输出缓冲区正确匹配
// 3. **任务分配控制**：控制任务在线程池中的分配顺序
// 4. **循环复用机制**：当索引超过RKNN线程数时，自动重置为0，实现循环使用
// 使用示例：
// [src/transcoder.cc:126]：if (m_cur_yolo >= config.rknn_thread) m_cur_yolo = 0;
// [src/transcoder.cc:139, 141, 143]：访问m_in_buffer_list和m_out_buffer_list
// [src/transcoder.cc:145]：m_cur_yolo++ 完成一轮任务后移动到下一个实例
```

##### 视频帧处理流程

```cpp
// 输入输出缓冲区管理 [src/transcoder.cc:124]
m_out_buffer_list.resize(config.rknn_thread, 
                        std::vector<uint8_t>(capture->getBufferSize()));

// 帧读取与处理 [src/transcoder.cc:135-162]
std::vector<uint8_t> data(capture->getBufferSize());
m_in_buffer_list.push_back(data);
int resize = capture->read((char *)m_in_buffer_list.at(m_cur_yolo).data(), data.size());

RkYolo *cur_yolo = m_rkyolo_list.at(m_cur_yolo);
cur_yolo->SetBuffers(m_in_buffer_list.at(m_cur_yolo).data(), 
                    m_out_buffer_list.at(m_cur_yolo).data());

m_pool->enqueue(&RkYolo::Inference, cur_yolo, config.width, config.height);
```

##### 编码与输出

```cpp
// 编码处理后的帧 [src/transcoder.cc:167]
frameSize = rk_encoder->encode(m_out_buffer_list.at(m_cur_yolo % config.rknn_thread).data(), 
                                resize, encodeData);

// 发送编码后的数据 [src/transcoder.cc:174-176]
if (onEncodedDataCallback && frameSize) {
    onEncodedDataCallback(std::vector<uint8_t>(encodeData + startCode, 
                                                encodeData + frameSize));
}
```

#### 4. 性能优化策略

1. **多线程并行处理**：使用线程池和多个 RkYolo 实例，充分利用 RK3588 的 3 个 NPU 核心
2. **硬件加速**：
   - 使用 RGA（Rockchip Graphics Accelerator）进行图像预处理
   - 使用 RKNN（Rockchip Neural Network）库进行 NPU 加速推理
   - 使用 MPP（Rockchip Multimedia Processing Platform）进行硬件编码
3. **内存优化**：
   - 预分配缓冲区，避免频繁内存分配
   - 使用内存映射（mmap）方式处理视频数据
4. **任务调度**：
   - 任务队列机制，平衡各个 NPU 核心负载
   - 循环分配任务到不同的 RkYolo 实例

#### 5. 配置参数与性能影响

| 参数 | 默认值 | 说明 | 性能影响 |
|------|--------|------|----------|
| `rknn_thread` | 3 | RKNN 线程数，应 ≤ 6 | 线程数增加会提高处理速度，但超过 6 无意义 |
| `width/height` | 640/480 | 视频分辨率 | 分辨率越高，处理时间越长，但检测精度可能提高 |
| `fps` | 30 | 帧率 | 帧率越高，CPU/GPU/NPU 负载越大 |
| `fix_qp` | 23 | 固定量化参数 | 较小值表示高质量低压缩率，较大值表示低质量高压缩率 |

#### 6. 推理速度慢于视频采集的解决方案

当 RK3588 NPU 推理速度慢于视频采集速度时，本项目通过以下方式解决：

##### 6.1 多线程并行推理 (ThreadPool + 多实例 RkYolo)

```cpp
// src/transcoder.cc:97
m_pool = new ThreadPool(config.rknn_thread);  // 默认 3 个线程

// src/transcoder.cc:100-101
for (int i = 0; i < config.rknn_thread; i++) {
    RkYolo *rkyolo = new RkYolo();  // 创建 3 个 RkYolo 实例
    rkyolo->Init((rknn_core_mask)(1 << (i % 3)));  // 绑定到不同 NPU 核心
}
```

**效果**：3 个 RkYolo 实例并行处理，充分利用 RK3588 的 3 个 NPU 核心

##### 6.2 异步推理 (不阻塞采集)

```cpp
// src/transcoder.cc:250
m_pool->enqueue(&RkYolo::Inference, cur_yolo, ...);  // 异步提交任务
// 采集线程继续下一帧，不等待推理完成
```

**效果**：视频采集和 NPU 推理并行进行

##### 6.3 缓冲机制 (只有积累足够帧才编码)

```cpp
// src/transcoder.cc:255
if (m_in_buffer_list.size() >= config.rknn_thread) {
    // 只有当缓冲区有 3 帧时才编码
    frameSize = rk_encoder->encode(...);
}
```

**效果**：
- 采集继续积累帧
- 推理在后台并行处理
- 编码器从缓冲区取已推理完成的帧

##### 6.4 处理流程图

```
摄像头采集 (30fps)
    │
    │ YUYV 帧
    ↓
[采集线程] ────────────────────────┐
    │                              │
    │ 提交推理任务                  │ 异步，不阻塞
    ↓                              ↓
[ThreadPool] ───────────────> [RkYolo 实例 1] ─┐
    │                              [RkYolo 实例 2] ─┼─ 并行推理
    │                              [RkYolo 实例 3] ─┘
    │                              │
    │ 积累 3 帧后                   │ 已推理完成
    ↓                              ↓
[编码器] <─────────────────────────┘
    │
    ↓
[Live555 RTP 推流]
```

##### 6.5 总结

| 问题 | 解决方案 |
|------|----------|
| 推理慢于采集 | 3 个 RkYolo 并行推理 |
| 阻塞问题 | 异步推理，采集与推理分离 |
| 帧丢失 | 缓冲机制，积累足够帧才编码 |

这样即使单帧推理需要 100ms（10fps），采集仍然可以 30fps 运行，通过并行处理和缓冲机制保证视频流畅。

#### 7. 极端情况：推理能力低于采集速度

**场景**：RK3588 3核 NPU 处理能力 = 60fps，视频采集 = 100fps

**处理方式**：

本项目**不能提高 NPU 性能**，但会尽量减少延迟：

| 情况 | 处理方式 |
|------|----------|
| 采集 100fps | 摄像头持续采集，存入缓冲区 |
| 推理 60fps | 3个实例并行，每秒处理60帧 |
| 缓冲区积累 | m_in_buffer_list 不断增大 |
| 输出 | 最多保持 60fps 输出（受限于 NPU 能力）|

**结果**：
- 视频流会不断积累在缓冲区
- 输出帧率 = 60fps（受限于 NPU 能力）
- 延迟 = 缓冲区帧数 / 60fps
- 如果缓冲区无限增长，可能导致内存溢出

**注意**：本项目没有实现丢帧策略，在极端情况下可能会出现问题。

**优化建议**：
1. 降低视频采集帧率（如改为 30fps 或 25fps）
2. 选择更轻量的模型（如 yolov5s 替代 yolov5m）
3. 降低分辨率

#### 8. 如何降低帧率和分辨率

修改 `configs/config.ini` 配置文件：

```ini
[video]
; 视频宽度
width = 640        ; 默认 640，可改为 320、480 等
; 视频高度
height = 480      ; 默认 480，可改为 240、360 等
; 帧率
fps = 30          ; 默认 30，可改为 25、20、15 等
```

**帧率设置示例**：

| fps 值 | 每秒采集帧数 | 适用场景 |
|--------|-------------|----------|
| 30 | 30帧 | 默认流畅画面 |
| 25 | 25帧 | PAL 制式，略微降低负载 |
| 20 | 20帧 | 中等负载 |
| 15 | 15帧 | 低功耗模式 |

**分辨率设置示例**：

| 分辨率 | 像素数 | 适用场景 |
|--------|--------|----------|
| 640x480 | 30.7万 | 默认，清晰度较好 |
| 480x360 | 17.3万 | 降低负载，轻量级 |
| 320x240 | 7.7万 | 最低负载，人脸检测 |

**调整建议**：

| NPU 能力 | 推荐配置 |
|----------|----------|
| 60fps 以上 | width=640, height=480, fps=30 |
| 30-60fps | width=640, height=480, fps=25 |
| 15-30fps | width=480, height=360, fps=20 |
| 15fps 以下 | width=320, height=240, fps=15 |

## 依赖库

- **OpenCV**：图像处理与计算机视觉库
- **Live555**：RTSP 服务器实现
- **MPP**：Rockchip 多媒体处理平台
- **RKNN**：Rockchip 神经网络处理库
- **libv4l2cc**：V4L2 摄像头访问封装库
- **RGA**：Rockchip 图形加速库

## 使用注意事项

1. **权限问题**：运行服务器需要访问摄像头设备和网络，建议使用 sudo 运行
2. **设备兼容性**：目前主要支持 YUY2 格式的 USB 摄像头
3. **模型选择**：根据需求选择合适的模型（yolov5s 速度快，yolov5m 精度高）
4. **NPU 线程配置**：线程数建议设置为 3 或 6，以获得最佳性能
5. **性能优化**：高分辨率或高帧率可能导致性能下降，可通过调整参数平衡质量与速度

## 版本说明

- **v1.0.0**：单 NPU 核心支持，对应 rktoolkit 1.5.0 及以下版本
- **v1.1.0**：多 NPU 核心支持，对应 rktoolkit 1.5.0 及以下版本
- **v2.0.0**：多 NPU 核心支持，对应 rktoolkit 1.5.2 及以上版本

## 常见问题

### Q: 服务器无法启动？

A: 检查以下几点：
1. 摄像头是否正确连接（ls /dev/video*）
2. 是否有访问摄像头的权限（使用 sudo）
3. 配置文件路径是否正确（确保在正确的目录运行）

### Q: 视频流无法播放？

A: 尝试：
1. 检查设备 IP 地址是否正确
2. 确认防火墙是否允许 RTSP 端口（默认 8554）
3. 尝试使用其他 RTSP 播放器（如 VLC）

### Q: 检测速度慢？

A: 优化建议：
1. 降低视频分辨率
2. 减少帧率
3. 使用 yolov5s 模型替代 yolov5m
4. 调整 NPU 线程数（建议 3 或 6）

## 许可证

本项目采用 MIT 许可证，详见 LICENSE 文件。

## 联系方式

如有问题或建议，欢迎通过以下方式联系：
- 提交 Issue
- 发送邮件
- 参与项目讨论

---

## Live555 / RTSP / RTP 技术详解

### Live555 库介绍

**Live555** 是一个**开源的 C++ 流媒体库**，不是本项目开发的，而是由 **Live Networks, Inc.** 维护的第三方库。

#### Live555 是什么？

- **官方网站**: http://www.live555.com/liveMedia/
- **开源协议**: LGPL
- **语言**: C++
- **支持平台**: Linux, Windows, macOS, iOS, Android 等

#### Live555 是第三方库吗？

**是的**，Live555 是第三方库：
- 不是操作系统自带的库
- 不是本项目开发的库
- 是独立的开源项目，需要单独下载和编译
- 在本项目中通过 `cmake/live555.cmake` 自动下载和编译

#### Live555 包含的组件

| 组件 | 作用 |
|------|------|
| `groupsock` | 网络套接字封装，处理 UDP/TCP |
| `liveMedia` | 核心流媒体模块，支持 RTP/RTSP |
| `UsageEnvironment` | 运行环境抽象层 |
| `BasicUsageEnvironment` | 基础运行环境实现 |

#### 在本项目中的使用

本项目通过 Live555 实现 RTSP 服务器：
1. CMake 会自动从官网下载 Live555 源码
2. 编译成静态库链接到主程序
3. 使用 Live555 的 API 创建 RTSP 服务器、RTPSink 等

#### 本项目的第三方库

| 库 | 类型 | 用途 |
|----|------|------|
| **Live555** | 第三方开源 | RTSP 服务器 |
| **OpenCV** | 第三方开源 | 图像处理 |
| **MPP (Rockchip)** | 官方库 | 硬件视频编码 |
| **RKNN (Rockchip)** | 官方库 | NPU 神经网络推理 |
| **RGA (Rockchip)** | 官方库 | 图形加速 |
| **libv4l2cc** | 第三方开源 | V4L2 摄像头封装 |

### 静态链接库 vs 动态链接库

#### 静态链接库 (Static Library)

- **文件后缀**: `.a` (Linux) / `.lib` (Windows)
- **链接方式**: 编译时将库代码复制到可执行文件
- **优点**:
  - 部署简单（不需要附带库文件）
  - 运行速度快（无运行时加载开销）
  - 版本固定，不会有库版本冲突
- **缺点**:
  - 可执行文件体积大
  - 更新库需要重新编译

#### 动态链接库 (Dynamic Library)

- **文件后缀**: `.so` (Linux) / `.dll` (Windows)
- **链接方式**: 运行时加载库文件
- **优点**:
  - 可执行文件体积小
  - 多个程序共享同一库，节省内存
  - 更新库不需要重新编译程序
- **缺点**:
  - 部署需要附带库文件
  - 可能有版本兼容问题
  - 运行时加载略有开销

#### 在本项目中的使用

| 库 | 链接方式 | 说明 |
|----|----------|------|
| Live555 | **静态链接** | 编译到可执行文件中，部署简单 |
| OpenCV | 动态链接 | 系统已安装或交叉编译时附带 |
| MPP | 动态链接 | Rockchip 系统库 |
| RKNN | 动态链接 | Rockchip 系统库 |
| RGA | 动态链接 | Rockchip 系统库 |
| libv4l2cc | 静态/动态 | 项目自带 |

本项目使用 Live555 库实现 RTSP 服务器，以下是具体使用细节：

#### 1. 头文件引入

| 文件 | 引入的 Live555 头文件 |
|------|------------------------|
| [`inc/CamRTSPServer.h`](inc/CamRTSPServer.h) | `<UsageEnvironment.hh>`, `<BasicUsageEnvironment.hh>`, `<GroupsockHelper.hh>`, `<liveMedia.hh>` |
| [`inc/CamFramedSource.h`](inc/CamFramedSource.h) | `<FramedSource.hh>`, `<UsageEnvironment.hh>` |
| [`inc/CamUnicastServerMediaSubsession.h`](inc/CamUnicastServerMediaSubsession.h) | `<OnDemandServerMediaSubsession.hh>`, `<StreamReplicator.hh>`, `<H264VideoRTPSink.hh>`, `<H264VideoStreamDiscreteFramer.hh>` |

#### 2. 核心组件使用

| 组件 | 所在文件 | 作用 |
|------|----------|------|
| `BasicTaskScheduler` | [`src/CamRTSPServer.cc:26`](src/CamRTSPServer.cc:26) | 创建任务调度器，管理事件循环 |
| `BasicUsageEnvironment` | [`src/CamRTSPServer.cc:27`](src/CamRTSPServer.cc:27) | 创建运行环境 |
| `RTSPServer` | [`src/CamRTSPServer.cc:59`](src/CamRTSPServer.cc:59) | 创建 RTSP 服务器，监听 8554 端口 |
| `CamFramedSource` | [`src/CamRTSPServer.cc:95`](src/CamRTSPServer.cc:95) | 自定义视频帧数据源，继承 FramedSource |
| `StreamReplicator` | [`src/CamRTSPServer.cc:101`](src/CamRTSPServer.cc:101) | 流复制器，支持多客户端共享同一数据源 |
| `ServerMediaSession` | [`src/CamRTSPServer.cc:104`](src/CamRTSPServer.cc:104) | 服务器媒体会话，管理一个视频流 |
| `CamUbicastServerMediaSubsession` | [`src/CamRTSPServer.cc:108`](src/CamRTSPServer.cc:108) | 单播媒体子会话 |
| `H264VideoRTPSink` | [`src/CamUnicastServerMediaSubsession.cc:42`](src/CamUnicastServerMediaSubsession.cc:42) | H.264 视频 RTP sink，负责封装 RTP 包 |
| `H264VideoStreamDiscreteFramer` | [`src/CamUnicastServerMediaSubsession.cc:34`](src/CamUnicastServerMediaSubsession.cc:34) | H.264 视频帧组装器 |

#### 3. RTSP 协议使用

```cpp
// src/CamRTSPServer.cc
server_ = RTSPServer::createNew(*env_, config.rtspPort);  // 端口 8554

// 设置 HTTP 隧道（可选，用于防火墙穿透）
server_->setUpTunnelingOverHTTP(config.httpPort);

// 获取 RTSP URL
server_->rtspURL(sms);
```

#### 4. RTP 协议使用

```cpp
// src/CamUnicastServerMediaSubsession.cc
// 创建 RTP Sink（H.264 视频）
auto sink = H264VideoRTPSink::createNew(envir(), rtpGroupsock, rtpPayloadTypeIfDynamic);
sink->setPacketSizes(udpDatagramSize_, udpDatagramSize_);  // 设置 RTP 包大小

// 创建视频源
auto source = replicator_->createStreamReplica();
return H264VideoStreamDiscreteFramer::createNew(envir(), source);
```

#### 5. RTCP 协议使用

```cpp
// src/CamUnicastServerMediaSubsession.cc
// RTCP 端口参数（由 Live555 自动处理）
Port const &clientRTCPPort,      // 客户端 RTCP 端口
Port &serverRTCPPort,             // 服务器 RTCP 端口
unsigned char rtcpChannelId,     // RTCP 通道 ID
```

**注意**：项目代码中只是传递 RTCP 参数给 Live555，**没有主动使用 RTCP 进行质量监控**。

#### 6. 数据流架构

```
[摄像头] ────────────────────────────────────────────────────────────────> [VLC 客户端]
    │                                                                       │
    ▼                                                                       │
[TransCoder]  (硬件编码 H.264)                                            │
    │                                                                       │
    ▼                                                                       │
[CamFramedSource] (Live555 FramedSource 基类) ──────────────────────────>│
    │  onEncodedData() 接收 H.264 数据                                      │
    │  deliverData() 投递帧数据                                             │
    ▼                                                                       │
[StreamReplicator] (Live555 StreamReplicator)                            │
    │  复制视频流给多个客户端                                                │
    ▼                                                                       │
[H264VideoStreamDiscreteFramer] (Live555)                                │
    │  组装 H.264 NAL 单元                                                  │
    ▼                                                                       │
[H264VideoRTPSink] (Live555 RTP) ───────────────────────────────────────>│
    │  封装 H.264 为 RTP 包                                                │
    │  RTP 负载类型: 96 (H.264)                                            │
    ▼                                                                       │
[Groupsock] (Live5  5 Groupsock 网络层)                                   │
    │  UDP/TCP 套接字管理                                                  │
    ▼                                                                       │
[网络传输] ──────────────────────────────────────────────────────────────>│
                                                                           │
═══════════════════════════════════════════════════════════════════════════
                                                                           │
[RTSP 控制通道] (Live555 RTSPServer) ◄────────────────────────────────────┘
    │                                                                       │
    ├── DESCRIBE: 客户端请求媒体描述                                       │
    ├── SETUP:   建立 RTP/RTCP 会话                                       │
    ├── PLAY:   开始播放                                                  │
    ├── PAUSE:  暂停播放                                                 │
    └── TEARDOWN: 关闭会话                                               │
                                                                           │
[RTCP 控制通道] (Live555 自动处理，本项目未使用)                          │
    │                                                                       │
    └── 丢包率、抖动统计 (由 Live555 框架自动处理，不主动读取)            │
```

#### 6.1 技术对应关系

| 技术 | 在本项目中的使用 | 对应组件/函数 |
|------|-----------------|---------------|
| **Live555** | 整个流媒体框架库 | 全部组件 |
| **RTSP** | 控制协议，建立/控制流会话 | `RTSPServer::createNew()` |
| **RTP** | 传输 H.264 视频数据 | `H264VideoRTPSink` |
| **RTCP** | 仅传递参数，未主动使用 | `clientRTCPPort`, `serverRTCPPort` |

#### 6.2 RTSP 与 RTP 的区别

| 协议 | 作用 | 类比 |
|------|------|------|
| **RTSP** | 控制协议，建立/控制流会话 | 遥控器（控制播放/暂停/停止） |
| **RTP** | 传输协议，传输实际音视频数据 | 送货员（传输实际的音视频数据） |

#### 6.3 简单理解

```
RTSP URL (rtsp://ip:8554/unicast)：用于建立连接和控制
RTP 数据：才是真正传输的视频内容
```

**所以：**
- **RTSP** = "我要看视频"（建立连接）
- **RTP** = "视频数据给你"（传输内容）

**本项目只传输视频（H.264），没有音频。**

#### 6.4 完整通信流程

```
客户端                                    服务器
   │                                        │
   │---- RTSP 控制命令 -------------------->│
   │   (DESCRIBE, SETUP, PLAY, TEARDOWN)   │
   │<--- RTSP 响应 ------------------------│
   │                                        │
   │<-------- RTP 音视频数据 --------------│
   │    (H.264 视频流，使用 RTP 封装)       │
   │                                        │
   │<------ RTCP 控制信息 (可选) ------------│
   │    (质量统计，Live555 自动处理)        │
```

#### 6.2 关键函数对应

| 阶段 | 使用的技术 | 函数/类 |
|------|-----------|---------|
| 服务器创建 | Live555 RTSP | `RTSPServer::createNew()` |
| 帧数据提供 | Live555 | `CamFramedSource::doGetNextFrame()` |
| RTP 封装 | Live555 RTP | `H264VideoRTPSink::createNew()` |
| 网络发送 | Live555 Groupsock | `Groupsock` 类 |
| 客户端控制 | RTSP | `DESCRIBE/SETUP/PLAY/TEARDOWN` |

#### 7. 配置参数

| 参数 | 默认值 | 说明 |
|------|--------|------|
| `rtsp_port` | 8554 | RTSP 服务端口 |
| `stream_name` | unicast | 流名称，URL 的一部分 |
| `max_packet_size` | 1500 | RTP 包最大大小（字节）|
| `max_buf_size` | 2000000 | 输出缓冲区大小 |
| `bitrate` | 2000 | 视频码率 (kbps) |
| `http_port` | 8000 | HTTP 隧道端口（可选）|

---

**注意**：本项目专为 Rockchip RK3588 平台设计，在其他平台上可能需要修改才能正常运行。

#### 9. 3个NPU核心异步处理，帧顺序怎么保证？

3个核心异步处理后的帧，是通过**轮转调度 + 缓冲机制**保证顺序的：

##### 9.1 轮转调度 (Round-robin)

```cpp
// src/transcoder.cc:215-243
m_cur_yolo = 0;  // 初始索引

// 主循环
for (;;) {
    if (m_cur_yolo >= config.rknn_thread) 
        m_cur_yolo = 0;  // 循环归零
    
    // 帧 0 → RkYolo[0]
    // 帧 1 → RkYolo[1]  
    // 帧 2 → RkYolo[2]
    // 帧 3 → RkYolo[0] (循环)
    
    RkYolo *cur_yolo = m_rkyolo_list.at(m_cur_yolo);
    cur_yolo->SetBuffers(m_in_buffer_list.at(m_cur_yolo).data(), 
                         m_out_buffer_list.at(m_cur_yolo).data());
    
    m_pool->enqueue(&RkYolo::Inference, cur_yolo, ...);
    
    m_cur_yolo++;  // 轮转到下一个
}
```

##### 9.2 缓冲机制 (同步编码)

```cpp
// src/transcoder.cc:255
// 只有积累到 rknn_thread 帧才开始编码
if (m_in_buffer_list.size() >= config.rknn_thread) {
    // 编码时也用轮转索引
    frameSize = rk_encoder->encode(
        m_out_buffer_list.at(m_cur_yolo % config.rknn_thread).data(), 
        resize, encodeData);
}
```

##### 9.3 缓冲区对应关系

```
缓冲区槽位:   [0]       [1]       [2]
            ┌─────┐   ┌─────┐   ┌─────┐
输入缓冲区:  │帧0  │   │帧1  │   │帧2  │
            └─────┘   └─────┘   └─────┘
              ↓         ↓         ↓
          RkYolo[0] RkYolo[1] RkYolo[2]
              ↓         ↓         ↓
            ┌─────┐   ┌─────┐   ┌─────┐
输出缓冲区:  │帧0* │   │帧1* │   │帧2* │  (*=带检测框)
            └─────┘   └─────┘   └─────┘
              ↓         ↓         ↓
          按顺序编码 → RTP 推流
```

##### 9.4 关键点

| 机制 | 说明 |
|------|------|
| 固定槽位 | 每个 RkYolo 实例有专属的输入/输出缓冲区 |
| 轮转写入 | 帧按顺序写入对应槽位 |
| 顺序读出 | 编码时按顺序从对应槽位读取 |
| 同步条件 | 积累到 N 帧才编码，保证有足够的帧已完成推理 |

**总结**：不是真正的"时间戳排序"，而是**固定槽位 + 顺序读写**的简单方式。只要推理时间相对稳定，帧顺序就不会乱。
