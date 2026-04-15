// src/rpcprovider.cc
#include "rpcprovider.h"
#include <iostream>
#include "mprpcapplication.h"
#include "include/rpcheader.pb.h"
#include "logger.h"
#include "zookeeperutil.h"
/*
 *service——name =>  service对象
 *service——methodname => method方法
 */
// 必须加上 RpcProvider:: 作用域，且参数类型必须完全一致
void RpcProvider::NotifyService(::google::protobuf::Service *service) {
    ServiceInfo service_info;

    // 你的逻辑代码，哪怕现在是空的也得有大括号 {}
    const google::protobuf::ServiceDescriptor *peserviceDesc = service->GetDescriptor();
    //获取服务名字
    std::string service_name = peserviceDesc->name();
    //获取服务对象
    int methodCnt = peserviceDesc->method_count();
    // std::cout << "service_name:" << service_name << std::endl;
    LOG_INFO("service_name:%s", service_name.c_str());

    for (int i = 0; i < methodCnt; ++i) {
        //获取服务方法的描述符
        const google::protobuf::MethodDescriptor *pmethodDesc = peserviceDesc->method(i);
        std::string method_name = pmethodDesc->name();
        service_info.m_methodMap.insert({method_name, pmethodDesc});

        LOG_INFO("method_name:%s", method_name.c_str());
    }
    service_info.m_service = service;
    m_serviceMap.insert({service_name, service_info});
}

void RpcProvider::Run() {
    // 你的网络监听逻辑代码
    std::string ip = MprpcApplication::GetInstance().GetConfig().Load("rpcserverip");
    uint16_t port = std::stoi(MprpcApplication::GetInstance().GetConfig().Load("rpcserverport"));
    muduo::net::InetAddress address(ip, port);

    // 创建TcpServer对象
    muduo::net::TcpServer server(&m_eventLoop, address, "RpcProvider");
    // 绑定连接回调和消息回调函数 (假设你有这些函数)
    server.setConnectionCallback(std::bind(&RpcProvider::OnConnection, this, std::placeholders::_1));

    server.setMessageCallback(std::bind(&RpcProvider::OnMessage, this, std::placeholders::_1,
                                        std::placeholders::_2, std::placeholders::_3));
    //设置muduo线程数量
    server.setThreadNum(4);

    m_threadPool.start(12);
    //把rpc节点要发布的服务注册到zk上，让rpcclient可以从zk上发现服务
    ZkClient zkCli;
    zkCli.Start();

    for (auto &sp: m_serviceMap) {
        // service_name
        std::string service_path = "/" + sp.first;
        zkCli.Create(service_path.c_str(), nullptr, 0);
        for (auto &mp: sp.second.m_methodMap) {
            // method_name
            std::string method_path = service_path + "/" + mp.first;
            char method_path_data[128] = {0};
            sprintf(method_path_data, "%s:%d", ip.c_str(), port);
            //ZOO_EPhEMERAL表示znode是临时节点
            zkCli.Create(method_path.c_str(), method_path_data, strlen(method_path_data), ZOO_EPHEMERAL);
        }
    }

    std::cout << "RpcProvider start service at " << ip << ":" << port << std::endl;
    //启动网络服务
    server.start();
    m_eventLoop.loop();
}

void RpcProvider::OnConnection(const muduo::net::TcpConnectionPtr &conn) {
    if (!conn->connected()) {
        //和rpcclient的连接断开了
        conn->shutdown();
    }
}

// 在框架内部，rpcprovider和rpclient之间的通信协商好protobuf数据的格式
//                                定义proto的message类型，进行数据头的序列化和反序列化
// service_name method_name args
// userservicelogin zhangsan 123456
// header——size+header+args
void RpcProvider::OnMessage(const muduo::net::TcpConnectionPtr &conn, muduo::net::Buffer *buffer, muduo::Timestamp) {
    //从buffer读取数据，进行反序列化
    std::string recv_buf = buffer->retrieveAllAsString();
    //从字符流中读取前4个字节的header_size
    uint32_t header_size = 0;
    recv_buf.copy((char *) &header_size, 4, 0);
    //根据header_size读取数据头的字符流，进行反序列化
    std::string rpc_header_str = recv_buf.substr(4, header_size);
    mprpc::RpcHeader rpcHeader;
    std::string service_name;
    std::string method_name;
    uint32_t args_size;
    if (rpcHeader.ParseFromString(rpc_header_str)) {
        service_name = rpcHeader.service_name();
        method_name = rpcHeader.method_name();
        args_size = rpcHeader.args_size();
    } else {
        std::cout << "rpc_header_str:" << rpc_header_str << " parse error!" << std::endl;
        return;
    }

    std::string args_str = recv_buf.substr(4 + header_size, args_size);


    // std::cout << "==================================================" << std::endl;
    // std::cout << "header_size:" << header_size << std::endl;
    // std::cout << "rpc_header_str:" << rpc_header_str << std::endl;
    // std::cout << "service_name:" << service_name << std::endl;
    // std::cout << "method_name:" << method_name << std::endl;
    // std::cout << "args_str: ";
    // for (unsigned char c: args_str)
    //     printf("%02x ", c);
    // std::cout << std::endl;
    // std::cout << "==================================================" << std::endl;

    auto it = m_serviceMap.find(service_name);
    if (it == m_serviceMap.end()) {
        std::cout << service_name << "is not exist!" << std::endl;
        return;
    }

    auto mit = it->second.m_methodMap.find(method_name);
    if (mit == it->second.m_methodMap.end()) {
        std::cout << service_name << ":" << method_name << " is not exist!" << std::endl;
        return;
    }

    google::protobuf::Service *service = it->second.m_service;
    const google::protobuf::MethodDescriptor *method = mit->second;

    //生成rpc方法调用的请求request和响应response参数
    google::protobuf::Message *request = service->GetRequestPrototype(method).New();

    if (!request->ParseFromString(args_str)) {
        std::cout << "request parse from args_str error!" << args_str << std::endl;
        return;
    }

    google::protobuf::Message *response = service->GetResponsePrototype(method).New();

    // 修正后的调用
    google::protobuf::Closure *done =
            google::protobuf::NewCallback<RpcProvider, const muduo::net::TcpConnectionPtr &, google::protobuf::Message
                *>(
                this,
                &RpcProvider::SendRpcResponse, conn,
                response
            );

    std::cout << "OnMessage thread ID: " << std::this_thread::get_id() << std::endl;
    //根据远端请求，调用当前rpc节点上发布的服务方法
    // new UserService().login(controller,request,response,done);
    // service->CallMethod(method, nullptr, request, response, done);
    m_threadPool.run([service, method, request, response, done]() {
        // 在业务线程池中执行耗时的 RPC 方法
        service->CallMethod(method, nullptr, request, response, done);

        // 【重要】当 CallMethod 执行完，done->Run() 会被调用（在你的 Login 函数里）
        // 但 request 和通过 New() 创建出来的对象需要在这里手动清理，或者在 SendRpcResponse 里清理
        // 建议在业务逻辑彻底完成后，由执行环境负责释放
        // delete request;
    });
}

void RpcProvider::SendRpcResponse(const muduo::net::TcpConnectionPtr &conn,
                                  google::protobuf::Message *response) {
    std::string response_str;
    if (response->SerializePartialToString(&response_str)) {
        //序列化成功后就通过网络把rpc方法执行结果发送回rpc的调用方
        conn->send(response_str);
    } else {
        std::cout << "serialize response_str error!" << std::endl;
    }
    delete response;
    conn->shutdown();
}



