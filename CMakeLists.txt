# 指定CMake最低版本要求为3.10
cmake_minimum_required(VERSION 3.10)

# 项目名称
project(RkYoloRtspServer)

# 设置C++标准为C++14
set(CMAKE_CXX_STANDARD 14)

# 设置编译类型为Debug模式
set(CMAKE_BUILD_TYPE Debug)

# 定义SSL支持选项，默认为启用
option(WITH_SSL "Enable SSL support" ON)

# 包含Live555库的CMake配置文件
include(cmake/live555.cmake)

# 添加libv4l2cc子目录到构建系统
add_subdirectory(thirdparty/libv4l2cc)

# 设置源文件目录变量
set(SOURCE_DIR "${CMAKE_SOURCE_DIR}/src")
# 设置头文件目录变量
set(INCLUDE_DIR "${CMAKE_SOURCE_DIR}/inc")
# 设置libv4l2cc库的头文件目录变量
set(V4L2CC_INC "${CMAKE_SOURCE_DIR}/thirdparty/libv4l2cc/inc")
# 设置RKNN库的头文件目录变量
set(RKNN_INC "${CMAKE_CURRENT_LIST_DIR}/thirdparty/librknn_api/include")
# 设置RKNN库的二进制文件目录变量（ARM64架构）
set(RKNN_IIB "${CMAKE_CURRENT_LIST_DIR}/thirdparty/librknn_api/aarch64")
# 设置RGA库的头文件目录变量
set(RGA_INC "${CMAKE_CURRENT_LIST_DIR}/thirdparty/rga/include")
# 设置RGA库的二进制文件目录变量（ARM64架构）
set(RGA_LIB "${CMAKE_CURRENT_LIST_DIR}/thirdparty/rga/aarch64")
# 设置MPP库的头文件目录变量
set(MPP_INC "${CMAKE_SOURCE_DIR}/thirdparty/mpp/include")
# 设置MPP库的二进制文件目录变量
set(MPP_LIB "${CMAKE_SOURCE_DIR}/thirdparty/mpp/lib")

# 查找OpenCV库
find_package(OpenCV REQUIRED)
# 输出OpenCV库的状态信息
message(STATUS "OpenCV library status:")
message(STATUS "    version: ${OpenCV_VERSION}")
message(STATUS "    libraries: ${OpenCV_LIBS}")
message(STATUS "    include path: ${OpenCV_INCLUDE_DIRS}")

# 设置链接库目录
link_directories(
    ${RKNN_IIB}    # RKNN库目录
    ${RGA_LIB}     # RGA库目录
    ${MPP_LIB}     # MPP库目录
    ${OpenCV_LIBRARIES}  # OpenCV库目录
)

# 设置头文件包含路径
include_directories(
    ${INCLUDE_DIR}        # 项目头文件目录
    ${V4L2CC_INC}         # libv4l2cc库头文件目录
    ${RKNN_INC}           # RKNN库头文件目录
    ${RGA_INC}            # RGA库头文件目录
    ${LIVE555_INC}        # Live555库头文件目录
    ${MPP_INC}            # MPP库头文件目录
    ${OpenCV_INCLUDE_DIRS} # OpenCV库头文件目录
)

# 递归查找源文件目录下的所有.c和.cpp文件
file(GLOB_RECURSE SRC_FILES
    "${SOURCE_DIR}/*.c*"
)

# 创建可执行文件
add_executable(${PROJECT_NAME} ${SRC_FILES} ${LIVE555_FILES} ${LIVE555_INC_FILES})

# 添加目标的头文件包含路径（私有）
target_include_directories(${PROJECT_NAME} PRIVATE ${INCLUDE_DIR})
target_include_directories(${PROJECT_NAME} PRIVATE ${SOURCE_DIR})
target_include_directories(${PROJECT_NAME} PRIVATE ${LIVE555_INC})

# 添加编译定义
target_compile_definitions(${PROJECT_NAME} PUBLIC ${LIVE555_CFLAGS})

# 列出需要链接的额外库
list(APPEND EXTRA_LIBS
    ${OpenCV_LIBS}       # OpenCV库
    rknnrt              # RKNN运行时库
    rga                 # RGA加速库
    pthread              # POSIX线程库
    v4l2cc              # libv4l2cc库
    rockchip_vpu        # Rockchip VPU库
    rockchip_mpp        # Rockchip MPP库
)

# 链接库到可执行文件
target_link_libraries(${PROJECT_NAME}
    ${EXTRA_LIBS}
)

# 如果找到OpenSSL库，链接OpenSSL::SSL目标
if(OpenSSL_FOUND)
    target_link_libraries(${PROJECT_NAME} OpenSSL::SSL)
endif()

# 复制配置文件目录到构建目录
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/configs DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
# 复制模型文件目录到构建目录
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/model DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
