#include <iostream>
#include <string>
#include "user.pb.h"
#include <mprpcapplication.h>
#include <rpcprovider.h>
#include <iostream>
#include <string>
#include <queue>
#include <mutex>
#include <thread>
#include <map>
#include <memory>
#include <cstdio> // popen, pclose, fgets

// 引入 Protobuf 生成的头文件
#include "sgs.pb.h"

using namespace std;

// 1. 定义玩家的游戏会话上下文
struct GameSession {
    std::queue<std::string> log_buffer; // 暂存这半秒内 AI 吐出来的日志
    std::mutex mtx; // 保护队列的互斥锁（防止读写冲突）
    bool is_running = false; // 标记后台的 Python 脚本是否还在运行
};

// 2. 继承 Protobuf 生成的基类，实现 RPC 服务
class SgsServiceRpc : public sgs::SgsService {
public:
    // ===================================================================
    // 接口 1：客户端发起登录并请求启动游戏
    // ===================================================================
    void LoginAndStart(::google::protobuf::RpcController *controller,
                       const ::sgs::LoginRequest *request,
                       ::sgs::StartResponse *response,
                       ::google::protobuf::Closure *done) override {
        string user = request->username();
        string pwd = request->password();

        // 模拟简单的鉴权
        if (pwd != "123456") {
            response->set_success(false);
            response->set_msg("密码错误，登录失败！");
            done->Run(); // 必须调用 done->Run()，底层框架才会把响应发出去
            return;
        }

        // 安全地获取或创建这个玩家的专属 Session
        std::shared_ptr<GameSession> session;
        {
            std::lock_guard<std::mutex> lock(m_session_mtx);
            if (m_sessions.find(user) == m_sessions.end()) {
                m_sessions[user] = std::make_shared<GameSession>();
            }
            session = m_sessions[user];
        }

        // 检查他是不是已经在打牌了
        {
            std::lock_guard<std::mutex> lock(session->mtx);
            if (session->is_running) {
                response->set_success(false);
                response->set_msg("您已经在游戏中了，请勿重复启动！");
                done->Run();
                return;
            }
            session->is_running = true;
        }

        // 🚨 灵魂操作：启动一个后台独立线程去跑 Python！绝不阻塞当前的 RPC 网络线程！
        std::thread([this, session]() {
            this->RunPythonBackend(session);
        }).detach();

        // 立刻告诉客户端：“启动成功，你可以开始拉取日志了”
        response->set_success(true);
        response->set_msg("登录成功！三国杀 AI 引擎已在后台启动...");
        done->Run();
    }

    // ===================================================================
    // 接口 2：客户端每隔 0.5 秒过来拉取一次日志
    // ===================================================================
    void PullLogs(::google::protobuf::RpcController *controller,
                  const ::sgs::PullLogsRequest *request,
                  ::sgs::PullLogsResponse *response,
                  ::google::protobuf::Closure *done) override {
        string user = request->username();
        std::shared_ptr<GameSession> session;

        // 查找玩家的 Session
        {
            std::lock_guard<std::mutex> lock(m_session_mtx);
            auto it = m_sessions.find(user);
            if (it != m_sessions.end()) {
                session = it->second;
            }
        }

        // 如果找不到这个玩家，说明他没点 Login 直接来拉日志，让他退出
        if (!session) {
            response->set_is_finished(true);
            done->Run();
            return;
        }

        // 加锁，把后台 Python 积攒在队列里的日志，全部倒腾给 response
        {
            std::lock_guard<std::mutex> lock(session->mtx);
            while (!session->log_buffer.empty()) {
                // response->add_logs() 是 protobuf 给 repeated 字段生成的追加方法
                response->add_logs(session->log_buffer.front());
                session->log_buffer.pop();
            }

            // 如果队列被掏空了，并且后台 Python 脚本也退出了，说明整局游戏彻底打完了
            if (!session->is_running && session->log_buffer.empty()) {
                response->set_is_finished(true);
            } else {
                response->set_is_finished(false);
            }
        }

        done->Run(); // 将这批日志发给客户端
    }

private:
    // 管理所有玩家 Session 的全局字典和锁
    std::map<std::string, std::shared_ptr<GameSession> > m_sessions;
    std::mutex m_session_mtx;

    // ===================================================================
    // 纯后台任务：执行 Python 并把终端输出塞进队列
    // ===================================================================
    void RunPythonBackend(std::shared_ptr<GameSession> session) {
        // ⚠️ 记得替换成你之前测试跑通的那个 conda 绝对路径和脚本的绝对路径！
        // 在 cd 命令之后，python 命令之前，直接 export 这三个变量！这样 Python 100% 能吃到！
        const char *cmd = "cd ../AgentScope-SGS && "
                "export LLM_API_KEY='YOUR_API_KEY_HERE' && "
                "export LLM_MODEL_ID='qwen-max' && "
                "export LLM_BASE_URL='https://dashscope.aliyuncs.com/compatible-mode/v1' && "
                "/Disk24_1/xb/miniconda3/envs/vxp/bin/python -u sgs_main.py 2>&1";
        // 注意：这里我已经帮你把 > /tmp/sgs_error.log 删掉了，直接走 2>&1 流回 C++
        FILE *pipe = popen(cmd, "r");
        if (pipe) {
            // ✅ 1. 增大缓冲区到 64KB，足以应对绝大多数 AI 输出
            char buffer[65536];

            // ✅ 2. 使用更稳健的读取逻辑
            while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
                std::string line_content(buffer);

                // 💡 这是一个细节：如果一行没读完（末尾不是换行符），
                // 下一次循环会继续读剩下的，直到拼成完整一行
                std::lock_guard<std::mutex> lock(session->mtx);
                session->log_buffer.push(line_content);
            }
            pclose(pipe);
        } else {
            // 如果连脚本都拉不起来，塞一条错误信息进去
            std::lock_guard<std::mutex> lock(session->mtx);
            session->log_buffer.push("[Server Error] 无法启动后台 AI 引擎！\n");
        }

        // 标记游戏已结束
        std::lock_guard<std::mutex> lock(session->mtx);
        session->is_running = false;
    }
};

class UserService : public fixbug::UserServiceRpc {
public:
    bool Login(const std::string &name, const std::string &pwd) {
        // std::cout << "doing local service:Login " << std::endl;
        // std::cout << "name:" << name << " pwd:" << pwd << std::endl;
        return true;
    }

    bool Register(uint32_t id, const std::string name, const std::string pwd) {
        std::cout << "doing local service:Register " << std::endl;
        std::cout << "id:" << id << "name:" << name << " pwd:" << pwd << std::endl;
        return true;
    }

    void Login(::google::protobuf::RpcController *controller,
               const ::fixbug::LoginRequest *request,
               ::fixbug::LoginResponse *response,
               ::google::protobuf::Closure *done) {
        std::string name = request->name();
        std::string pwd = request->pwd();

        bool login_result = Login(name, pwd);

        fixbug::ResultCode *code = response->mutable_result();
        code->set_errcode(0);
        code->set_errmsg("");
        response->set_success(login_result);

        done->Run();
    }

    virtual void Register(::google::protobuf::RpcController *controller,
                          const ::fixbug::RegisterRequest *request,
                          ::fixbug::RegisterResponse *response,
                          ::google::protobuf::Closure *done) {
        uint32_t id = request->id();
        std::string name = request->name();
        std::string pwd = request->pwd();

        bool ret = Register(id, name, pwd);

        response->mutable_result()->set_errcode(0);
        response->mutable_result()->set_errmsg("");
        response->set_success(ret);

        done->Run();
    }
};

int main(int argc, char **argv) {
    MprpcApplication::Init(argc, argv);

    RpcProvider provider;
    provider.NotifyService(new SgsServiceRpc());
    provider.NotifyService(new UserService());


    provider.Run();

    return 0;
}
