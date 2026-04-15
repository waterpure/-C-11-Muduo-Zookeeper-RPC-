
#set(SRC_LIST callfriendservice.cc ../friend.pb.cc)

# 1. 先把大家都要用到的公共协议文件打包
set(PB_SRCS ../user.pb.cc ../sgs.pb.cc)

# 2. 单独编译 consumer (只用 calluserservice.cc 和公共协议)
add_executable(consumer calluserservice.cc ${PB_SRCS})
target_link_libraries(consumer mprpc "/usr/local/lib/libprotobuf.so")

# 3. 单独编译 benchmark (只用 benchmark.cc 和公共协议)
add_executable(benchmark benchmark.cc ${PB_SRCS})
target_link_libraries(benchmark mprpc "/usr/local/lib/libprotobuf.so")

