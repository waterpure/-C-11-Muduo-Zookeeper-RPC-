#include <mprpcchannel.h>
#include <rpcheader.pb.h>
#include <string>
#include <sys/types.h>
#include <sys/socket.h>
#include <errno.h>
#include <unistd.h>
#include <netinet/in.h>
#include <mprpcapplication.h>
#include <arpa/inet.h>
#include <errno.h>
#include "mprpccontroller.h"
#include "zookeeperutil.h"
#include "mprpcapplication.h"

MprpcChannel::MprpcChannel() {
}

void MprpcChannel::CallMethod(const google::protobuf::MethodDescriptor *method,
                              google::protobuf::RpcController *controller,
                              const google::protobuf::Message *request,
                              google::protobuf::Message *response,
                              google::protobuf::Closure *done) {
    const google::protobuf::ServiceDescriptor *sd = method->service();
    std::string service_name = sd->name();
    std::string method_name = method->name();

    int args_size = 0;
    std::string args_str;
    if (request->SerializeToString(&args_str)) {
        args_size = args_str.size();
    } else {
        controller->SetFailed("serialize error!");
        return;
    }

    mprpc::RpcHeader rpcHeader;
    rpcHeader.set_service_name(service_name);
    rpcHeader.set_method_name(method_name);
    rpcHeader.set_args_size(args_size);

    uint32_t header_size = 0;

    std::string rpc_header_str;
    if (rpcHeader.SerializeToString(&rpc_header_str)) {
        header_size = rpc_header_str.size();
    } else {
        controller->SetFailed("serialize error!");
        return;
    }


    //组织待发送的rpc请求报文
    std::string send_rpc_str;
    send_rpc_str.insert(0, std::string((char *) &header_size, 4));
    send_rpc_str += rpc_header_str;
    send_rpc_str += args_str;

    // std::cout << "==================================================" << std::endl;
    // std::cout << "header_size:" << header_size << std::endl;
    // std::cout << "rpc_header_str:" << rpc_header_str << std::endl;
    // std::cout << "service_name:" << service_name << std::endl;
    // std::cout << "method_name:" << method_name << std::endl;
    // std::cout << "args_str: " << request->ShortDebugString() << std::endl;
    // std::cout << "==================================================" << std::endl;
    //使用tcp编程完成tcp方法的远程调用
    int clientfd = socket(AF_INET, SOCK_STREAM, 0);
    if (-1 == clientfd) {
        char errtxt[512] = {0};
        sprintf(errtxt, "create socket error! errno:%d", errno);
        controller->SetFailed(errtxt);
        return;
    }


    std::string method_path = "/" + service_name + "/" + method_name;

    // 这样既安全又符合你框架的设计风格
    std::string host_data = MprpcApplication::GetZkClient().GetData(method_path.c_str());


    if (host_data == "") {
        controller->SetFailed(method_path + "is not exist!");
        return;
    }

    int idx = host_data.find(":");
    if (idx == -1) {
        controller->SetFailed(method_path + " address is invalid!");
        return;
    }

    std::string ip = host_data.substr(0, idx);
    u_int16_t port = atoi(host_data.substr(idx + 1, host_data.size() - idx).c_str());


    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    server_addr.sin_addr.s_addr = inet_addr(ip.c_str());


    if (-1 == connect(clientfd, (struct sockaddr *) &server_addr, sizeof(server_addr))) {
        close(clientfd);
        char errtxt[512] = {0};
        sprintf(errtxt, "connect error! errno:%d", errno);
        controller->SetFailed(errtxt);
        return;
    }

    if (-1 == send(clientfd, send_rpc_str.c_str(), send_rpc_str.size(), 0)) {
        close(clientfd);
        char errtxt[512] = {0};
        sprintf(errtxt, "send error! errno:%d", errno);
        controller->SetFailed(errtxt);
        return;
    }
    struct timeval tv;
    tv.tv_sec = 3; // 3 秒
    tv.tv_usec = 0; // 0 微秒
    setsockopt(clientfd, SOL_SOCKET, SO_RCVTIMEO, (const char *) &tv, sizeof(tv));
    // ==============================================================


    // 1. 定义一个足够大的缓冲区，但在堆上
    char *recv_buf = new char[1024 * 128]; // 128KB 足够了
    int recv_size = recv(clientfd, recv_buf, 1024 * 128, 0);

    if (recv_size <= 0) {
        delete[] recv_buf; // 记得释放！
        close(clientfd);
        if (recv_size < 0) {
            controller->SetFailed("RPC接收超时或网络错误！");
        } else {
            controller->SetFailed("RPC连接被对方关闭，未读到有效数据！");
        }
        return;
    }

    // 2. 使用 ParseFromArray 直接解析字节流（不依赖 \0）
    if (!response->ParseFromArray(recv_buf, recv_size)) {
        delete[] recv_buf;
        close(clientfd);
        controller->SetFailed("parse error!");
        return;
    }

    delete[] recv_buf; // 释放内存
    close(clientfd);
}


