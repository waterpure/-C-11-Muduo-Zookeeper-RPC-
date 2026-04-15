#include <iostream>
#include <thread>
#include <vector>
#include <chrono>
#include <atomic>
#include <iomanip> // 用于表格对齐
#include "mprpcapplication.h"
#include "user.pb.h"
#include <zookeeper/zookeeper.h>

using namespace std;

// 全局原子变量
std::atomic<int> success_count(0);
std::atomic<int> fail_count(0);

// ==============================================================
// 这里保留你原本的 BenchmarkTask 函数，一行都不用改！
// ==============================================================
// 把 task 改成接收一个 vector 引用，用来存耗时
void BenchmarkTask(int requests_per_thread, std::vector<double> &latencies) {
    MprpcChannel channel;
    fixbug::UserServiceRpc_Stub stub(&channel);

    for (int i = 0; i < requests_per_thread; ++i) {
        fixbug::LoginRequest request;
        request.set_name("benchmark_user");
        request.set_pwd("123456");
        fixbug::LoginResponse response;
        MprpcController controller;

        // 👇 记录单次请求开始时间
        auto req_start = chrono::high_resolution_clock::now();

        stub.Login(&controller, &request, &response, nullptr);

        // 👇 记录单次请求结束时间并计算毫秒差
        auto req_end = chrono::high_resolution_clock::now();
        double req_time = chrono::duration<double, std::milli>(req_end - req_start).count();
        latencies.push_back(req_time); // 存入数组

        if (!controller.Failed() && response.success()) {
            success_count++;
        } else {
            fail_count++;
        }
    }
}

// ==============================================================
// 核心逻辑：封装单次测试过程
// ==============================================================
void RunSingleTest(int thread_num, int requests_per_thread) {
    success_count = 0;
    fail_count = 0;
    int total_requests = thread_num * requests_per_thread;

    // 创建一个二维数组，每个线程一个一维数组，避免加锁竞争
    std::vector<std::vector<double> > all_latencies(thread_num);
    vector<thread> threads;

    auto start_time = chrono::high_resolution_clock::now();

    for (int i = 0; i < thread_num; ++i) {
        all_latencies[i].reserve(requests_per_thread); // 预分配内存，提升性能
        threads.emplace_back(BenchmarkTask, requests_per_thread, std::ref(all_latencies[i]));
    }

    for (auto &t: threads) {
        t.join();
    }

    auto end_time = chrono::high_resolution_clock::now();
    double time_used = chrono::duration<double>(end_time - start_time).count();

    // 👇 核心：合并所有线程的耗时数据并排序计算 P99
    std::vector<double> merged_latencies;
    merged_latencies.reserve(total_requests);
    for (int i = 0; i < thread_num; ++i) {
        merged_latencies.insert(merged_latencies.end(), all_latencies[i].begin(), all_latencies[i].end());
    }

    // 从小到大排序
    std::sort(merged_latencies.begin(), merged_latencies.end());

    // 取第 99% 位置的值
    double p99_latency = 0.0;
    if (!merged_latencies.empty()) {
        int p99_index = merged_latencies.size() * 0.99;
        p99_latency = merged_latencies[p99_index];
    }

    double qps = total_requests / time_used;

    // 打印时把 P99 加上去
    cout << "| " << setw(8) << thread_num
            << " | " << setw(10) << total_requests
            << " | " << setw(8) << success_count
            << " | " << setw(8) << fail_count << " | " << setw(8) << fixed << setprecision(2) << time_used
            << " | " << setw(10) << fixed << setprecision(1) << qps
            << " | " << setw(10) << fixed << setprecision(2) << p99_latency << " |" << endl; // 这里输出的就是 P99 了！
}

int main(int argc, char **argv) {
    // 强行关闭 ZK 烦人的日志
    zoo_set_debug_level(ZOO_LOG_LEVEL_ERROR);
    MprpcApplication::Init(argc, argv);

    // ==============================================================
    // 📊 配置你想测试的参数组合：{并发线程数, 每个线程请求数}
    // ==============================================================
    vector<pair<int, int> > test_configs = {
        {10, 200}, // 预热阶段
        {50, 200}, // 轻度并发
        {100, 200}, // 中度并发
        {150, 200}, // 逼近极限
        {200, 200}, // 压力阶段
        {250, 200}, // 极限探索
        {300, 200} // 突破内核阈值测试
    };

    cout << "\n🚀 开始自动化梯度压测..." << endl;
    cout << "---------------------------------------------------------------------------------" << endl;
    cout << "| 线程数   | 总请求量   | 成功数   | 失败数   | 耗时(s)  | QPS (次/秒) | P99(ms) |" << endl;
    cout << "---------------------------------------------------------------------------------" << endl;

    for (auto config: test_configs) {
        RunSingleTest(config.first, config.second);

        // 🚨 救命机制：强行休眠 3 秒，等待 TCP 的 TIME_WAIT 状态回收，防止端口耗尽！
        std::this_thread::sleep_for(std::chrono::seconds(3));
    }

    cout << "---------------------------------------------------------------------------------" << endl;
    cout << "✅ 全部压测完毕！请挑选 QPS 最高且失败率为 0（或极低）的数据写入简历。" << endl;

    return 0;
}
