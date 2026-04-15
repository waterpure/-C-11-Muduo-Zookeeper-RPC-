cmake_minimum_required(VERSION 3.10)
project(mprpc)


#生成debug版本进行gdb调试
set(CMAKE_BUILD_TYPE "Debug")

# 1. 【核心】强制指定新版本 Protobuf 路径，防止它去读系统自带的 3.8
# 这里直接指定你之前查到的 /usr/local 路径
set(Protobuf_INCLUDE_DIR "/usr/local/include")
set(Protobuf_LIBRARIES "/usr/local/lib/libprotobuf.so")
set(Protobuf_PROTOC_EXECUTABLE "/usr/local/bin/protoc")

# 2. 寻找 Protobuf 官方包，它会优先使用上面 set 的路径
find_package(Protobuf REQUIRED)

# 3. 输出一下找到的版本，方便你在 CMake 面板确认
message(STATUS "Protobuf version: ${Protobuf_VERSION}")
message(STATUS "Protobuf include: ${Protobuf_INCLUDE_DIRS}")

# 4. 设置输出路径
set(EXECUTABLE_OUTPUT_PATH ${PROJECT_SOURCE_DIR}/bin)
set(LIBRARY_OUTPUT_PATH ${PROJECT_SOURCE_DIR}/lib)

# 5. 【核心】使用 BEFORE 关键字，确保 /usr/local 的头文件优先级最高
include_directories(BEFORE ${Protobuf_INCLUDE_DIRS})
include_directories(${PROJECT_SOURCE_DIR}/src/include)
include_directories(${PROJECT_SOURCE_DIR}/example)


link_directories(${PROJECT_BINARY_DIR}/lib)

# 告诉编译器（和 IDE）去哪里找头文件


add_subdirectory(src)
add_subdirectory(example)
add_subdirectory(sgs)
