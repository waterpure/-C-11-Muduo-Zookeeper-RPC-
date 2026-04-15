
set(SRC_LIST userservice.cc ../user.pb.cc ../sgs.pb.cc)
#set(SRC_LIST friendservice.cc ../friend.pb.cc)

add_executable(provider ${SRC_LIST})
target_link_libraries(provider mprpc "/usr/local/lib/libprotobuf.so")



