# C++ `.h/.cc` 阅读适应手册（CamRTSPServer 实战）

## 1. 目标

把阅读方式从“按文件顺序读完”改成“按符号跳转读完”：

1. 先看 `.h` 的接口骨架（做什么）。
2. 再看 `.cc` 的对应实现（怎么做）。
3. 最后回到调用链确认行为（何时做）。

这个仓库里的 `CamRTSPServer` 就是典型样本。

## 2. 先锁定接口与映射（当前仓库实测）

### 2.1 接口声明（`inc/CamRTSPServer.h`）

- `stopServer`：`inc/CamRTSPServer.h:29`
- `addTranscoder`：`inc/CamRTSPServer.h:31`
- `run`：`inc/CamRTSPServer.h:33`

### 2.2 声明 -> 实现映射（`src/CamRTSPServer.cc`）

- `stopServer` -> `src/CamRTSPServer.cc:218`
- `run` -> `src/CamRTSPServer.cc:273`
- `announceStream` -> `src/CamRTSPServer.cc:324`
- `addMediaSession` -> `src/CamRTSPServer.cc:342`
- `addTranscoder` -> `src/CamRTSPServer.cc:418`

### 2.3 入口调用链（先看主流程）

从 `src/main.cc` 往下追：

1. `CamRTSPServer server`：`src/main.cc:25`
2. `server.addTranscoder(...)`：`src/main.cc:26`
3. `server.run()`：`src/main.cc:27`

## 3. 三遍阅读法（每轮 15-20 分钟）

### 第一遍（2-3 分钟）：只读头文件骨架

只看 `public` 接口和成员变量，不看细节注释。

本类建议先看这几个状态：

- `watcher_`：`inc/CamRTSPServer.h:36`
- `scheduler_`：`inc/CamRTSPServer.h:37`
- `env_`：`inc/CamRTSPServer.h:38`
- `server_`：`inc/CamRTSPServer.h:39`
- `config`：`inc/CamRTSPServer.h:40`
- `transcoders_`：`inc/CamRTSPServer.h:44`
- `allocatedVideoSources`：`inc/CamRTSPServer.h:49`

第一遍结束时，你应能回答：

1. 这个类对外提供哪 3 个主要动作？
2. 这个类依赖哪些关键状态？

### 第二遍（5 分钟）：从入口追直接调用

从 `src/main.cc:25` 开始，按 `构造 -> addTranscoder -> run` 追。

在 `run` 内，只看直接关键动作，不向下发散：

1. 创建服务：`RTSPServer::createNew` 在 `src/CamRTSPServer.cc:279`
2. 进入事件循环：`doEventLoop` 在 `src/CamRTSPServer.cc:319`
3. 会话注册发生在 `addMediaSession` 里的 `server_->addServerMediaSession`：`src/CamRTSPServer.cc:409`

目标：先拿到主流程图，再补局部细节。

### 第三遍（10 分钟）：问题驱动回看实现

一次只问一个问题，只打开一个函数块：

- “流媒体 session 在哪创建并注册？”
  - 创建：`src/CamRTSPServer.cc:342`
  - 注册：`src/CamRTSPServer.cc:409`
- “服务怎么停？”
  - `stopServer` 改 `watcher_`：`src/CamRTSPServer.cc:225`
  - `run` 里 `doEventLoop(&watcher_)` 观察该标志：`src/CamRTSPServer.cc:319`

看完即返回调用点，不继续扩散到第三方库内部。

## 4. VS Code 固定操作（建议长期保持）

1. 左右分屏：左 `inc/*.h`，右 `src/*.cc`。
2. `F12`：跳到定义。
3. `Alt+F12`：Peek Definition（不离开当前上下文）。
4. `Shift+F12`：查引用（看谁调用它）。
5. `Ctrl+P` 输入同名文件快速切换：`CamRTSPServer.h` / `CamRTSPServer.cc`。

## 5. 状态表（本类已填好）

| 状态 | 谁创建 | 谁持有 | 谁释放/结束 | 在哪改值 |
| --- | --- | --- | --- | --- |
| `scheduler_` | `BasicTaskScheduler::createNew` (`src/CamRTSPServer.cc:165`) | `CamRTSPServer` | `delete scheduler_` (`src/CamRTSPServer.cc:199`) | 构造时赋值 |
| `env_` | `BasicUsageEnvironment::createNew` (`src/CamRTSPServer.cc:170`) | `CamRTSPServer` | `env_->reclaim` (`src/CamRTSPServer.cc:192`) | 构造时赋值 |
| `server_` | `RTSPServer::createNew` (`src/CamRTSPServer.cc:279`) | `CamRTSPServer` | `Medium::close(server_)` (`src/CamRTSPServer.cc:180`) | `run` 中赋值 |
| `watcher_` | 构造初始化为 `0` (`src/CamRTSPServer.cc:108`) | `CamRTSPServer` | 析构置回 `0` (`src/CamRTSPServer.cc:210`) | `stopServer` 置 `'s'` (`src/CamRTSPServer.cc:225`) |

## 6. 边界与常见误区

1. 不是所有实现都在 `.cc`，模板和 `inline` 常在 `.h`。
2. 不要第一遍就钻 Live555 源码，先盯项目边界函数。
3. 行号会变化，定位时优先“符号名 + 跳转”，行号只做辅助。

## 7. 自测清单（按时限）

1. 30 秒：说出 `run()` 从哪被调用到哪实现。  
   参考：`src/main.cc:27` -> `src/CamRTSPServer.cc:273`
2. 1 分钟：定位“停止服务”的真实改动点。  
   参考：`src/CamRTSPServer.cc:225` (`watcher_ = 's'`)
3. 2 分钟：定位“媒体会话创建 + 注册”。  
   参考：`src/CamRTSPServer.cc:342` + `src/CamRTSPServer.cc:409`
4. 2 分钟：说出接口定义处 vs 行为实现处。  
   参考：`inc/CamRTSPServer.h` vs `src/CamRTSPServer.cc`

## 8. 每次阅读打卡模板（可复用到其他类）

```text
类名：
入口调用点：
对外接口（3-5个）：
关键状态（4个）：
主流程（3步）：
今天只回答的一个问题：
对应函数位置：
结论（一句话）：
```

## 9. 快速定位命令（可选）

```bash
rg -n "CamRTSPServer|stopServer|run\\(|addMediaSession|announceStream" inc/CamRTSPServer.h src/CamRTSPServer.cc src/main.cc
```
