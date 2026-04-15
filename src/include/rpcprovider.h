#pragma once
#include <google/protobuf/service.h>

#include <muduo/net/TcpServer.h>
#include <muduo/net/EventLoop.h>
#include <muduo/net/InetAddress.h>
#include <muduo/net/TcpConnection.h>

#include <string>
#include <google/protobuf/descriptor.h>
#include <functional>
#include <unordered_map>
#include <muduo/base/ThreadPool.h>

class RpcProvider {
public:
    //框架提供给外部调用的，发布rpc方法的函数接口
    void NotifyService(::google::protobuf::Service *service);

    //启动rpc服务节点，开始提供rpc远程网络调用服务
    void Run();

private:
    muduo::net::EventLoop m_eventLoop;
    muduo::ThreadPool m_threadPool;

    struct ServiceInfo {
        google::protobuf::Service *m_service; //保存服务对象
        std::unordered_map<std::string, const google::protobuf::MethodDescriptor *> m_methodMap;
    };

    //存储注册成功的服务对象和服务方法
    std::unordered_map<std::string, ServiceInfo> m_serviceMap;

    //新的socket连接回调
    void OnConnection(const muduo::net::TcpConnectionPtr &conn);

    // 在成员函数参数或变量声明时加上前缀
    void OnMessage(const muduo::net::TcpConnectionPtr &, muduo::net::Buffer *, muduo::Timestamp);

    // closure的回调操作，用于序列化rpc的响应和网络发送
    // 确保这里没有 const，也没有 &
    void SendRpcResponse(const muduo::net::TcpConnectionPtr &, google::protobuf::Message *);
};
