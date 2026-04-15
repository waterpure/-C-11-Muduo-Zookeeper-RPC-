#aux_source_directory(. SRC_LIST)
set(SRC_LIST
        mprpcconfig.cc
        mprpcapplication.cc
        rpcheader.pb.cc
        rpcprovider.cc
        mprpcchannel.cc
        mprpccontroller.cc
        logger.cc
        zookeeperutil.cc
        ../sgs/test_python.cpp
)
# 显式列出所有参与编译的文件
add_library(mprpc ${SRC_LIST})

# 确保安装了 Protobuf 依赖
# 这里的顺序有讲究：先写高层库，再写底层库
target_link_libraries(mprpc
        muduo_net
        muduo_base
        "/usr/local/lib/libprotobuf.so"
        pthread
        zookeeper_mt
)









