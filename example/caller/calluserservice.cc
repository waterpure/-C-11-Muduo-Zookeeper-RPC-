#include <iostream>
#include <mprpcapplication.h>
#include <user.pb.h>
#include <mprpcchannel.h>
#include <thread>
#include "sgs.pb.h"
using namespace std;

int main(int argc, char **argv) {
    MprpcApplication::Init(argc, argv);


    MprpcChannel mprpc_channel;

    fixbug::UserServiceRpc_Stub user_stub(&mprpc_channel);
    sgs::SgsService_Stub sgs_stub(&mprpc_channel);


    while (true) {
        std::cout << "请输入你要执行的操作 (1: Login, 2: Register, 3: AI play, 0: Exit): ";
        int choice;
        std::cin >> choice;
        if (choice == 1) {
            fixbug::LoginRequest request;
            request.set_name("zhangsan");
            request.set_pwd("123456");


            fixbug::LoginResponse response;
            user_stub.Login(nullptr, &request, &response, nullptr);
            std::cout << "Login result: " << response.success() << std::endl;

            if (0 == response.result().errcode()) {
                std::cout << "rpc register response success:" << response.success() << std::endl;
            } else {
                std::cout << "rpc register response error:" << response.result().errmsg() << std::endl;
            }
        } else if (choice == 2) {
            fixbug::RegisterRequest request;
            request.set_id(100);
            request.set_name("zhangsan");
            request.set_pwd("123456");
            fixbug::RegisterResponse response;
            user_stub.Register(nullptr, &request, &response, nullptr);
            if (0 == response.result().errcode()) {
                std::cout << "rpc login response success:" << response.success() << std::endl;
            } else {
                std::cout << "rpc login response error:" << response.result().errmsg() << std::endl;
            }
        } else if (choice == 3) {
            sgs::LoginRequest login_req;
            login_req.set_username("xb_player"); // 你的用户名
            login_req.set_password("123456"); // 密码

            sgs::StartResponse login_rsp;

            cout << "正在连接服务端，请求启动三国杀 AI 引擎..." << endl;

            // 发起同步 RPC 调用
            sgs_stub.LoginAndStart(nullptr, &login_req, &login_rsp, nullptr);

            // 检查服务端是否同意启动
            if (!login_rsp.success()) {
                cerr << "❌ 启动失败: " << login_rsp.msg() << endl;
                return -1;
            }
            cout << "✅ " << login_rsp.msg() << endl;
            cout << "==================================================" << endl;

            // ===================================================================
            // 第二阶段：进入轮询（Polling）模式，疯狂拉取日志
            // ===================================================================
            sgs::PullLogsRequest log_req;
            log_req.set_username("xb_player"); // 告诉服务端我是谁，别把别人的日志发给我

            while (true) {
                sgs::PullLogsResponse log_rsp;

                MprpcController pull_ctrl; // 每次循环新建一个控制对象

                // 关键：传入 &pull_ctrl
                sgs_stub.PullLogs(&pull_ctrl, &log_req, &log_rsp, nullptr);

                if (pull_ctrl.Failed()) {
                    // 报错了也不要紧，打印出来，sleep 一下继续下一次循环
                    // 不要让程序死掉！
                    std::cout << "ZK/网络抖动中: " << pull_ctrl.ErrorText() << std::endl;
                    std::this_thread::sleep_for(std::chrono::seconds(1));
                    continue;
                }


                // 遍历并打印拉取到的所有日志行
                for (int i = 0; i < log_rsp.logs_size(); ++i) {
                    // 注意：Python 传过来的字符串自带 '\n'，所以这里绝不能加 endl，否则会空行严重
                    cout << log_rsp.logs(i) << std::flush;
                }

                // 检查服务端是否发来了“游戏结束”的最终信号
                if (log_rsp.is_finished()) {
                    cout << "==================================================" << endl;
                    cout << "🎉 收到服务端信号：本局三国杀对局已彻底结束！" << endl;
                    break; // 跳出死循环，准备退出程序
                }

                // 🚨 极其关键的延时：睡 500 毫秒 (0.5秒)
                // 如果不加这行，你的客户端一秒钟会向服务端发几万次拉取请求，瞬间把 CPU 和网络打满！
                std::this_thread::sleep_for(std::chrono::milliseconds(2000));
            }
        } else if (choice == 0) {
            break; // 退出循环，走到 return 0 结束程序
        }
    }

    return 0;
}
