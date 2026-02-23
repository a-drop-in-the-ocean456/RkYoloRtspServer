#include <iostream>          // C++ 标准输入输出头文件（本文件未直接使用，但保留以备扩展）
#include "CamRTSPServer.h"   // RTSP 服务器封装类声明
#include "INIReader.h"       // INI 配置文件读取工具
#include "log.h"             // 日志系统接口与日志级别定义

int LogLevel;                // 全局日志级别变量（由日志系统使用）
int main()                   // 程序入口：主线程从这里开始执行
{
    INIReader configs("./configs/config.ini");  // 读取配置文件（相对路径 configs/config.ini）
    if (configs.ParseError() < 0) {             // 判断配置文件是否成功解析
        printf("read config failed.");          // 解析失败时输出错误信息
        exit(1);                                // 直接退出程序并返回错误码
    } else {                                    // 解析成功则继续初始化日志系统
        std::string level = configs.Get("log", "level", "NOTICE");  // 从 [log] 读取日志级别，默认 NOTICE
        if (level == "NOTICE") {                // 当配置为 NOTICE 时
            initLogger(NOTICE);                 // 初始化日志为 NOTICE 级别
        } else if (level == "INFO") {           // 当配置为 INFO 时
            initLogger(INFO);                   // 初始化日志为 INFO 级别
        } else if (level == "ERROR") {          // 当配置为 ERROR 时
            initLogger(ERROR);                  // 初始化日志为 ERROR 级别
        }
    }

    try {                                       // 保护服务器启动过程，捕获可能的参数异常
        CamRTSPServer server;                   // 创建 RTSP 服务器实例
        server.addTranscoder(std::make_shared<TransCoder>());  // 添加转码器实例（负责采集/推理/编码）
        server.run();                           // 启动服务器主循环（通常为阻塞调用）
    } catch (const std::invalid_argument &err) { // 捕获参数错误等异常
        LOG(ERROR, err.what());                 // 记录异常信息到日志
    }

    LOG(INFO, "test.");                         // 程序结束前的示例日志（可用于运行确认）
    return 0;                                   // 正常退出，返回 0
}
