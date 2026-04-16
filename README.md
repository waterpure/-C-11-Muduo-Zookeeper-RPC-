
**基于 C++11 & Muduo & Zookeeper 的高性能分布式 RPC 框架**

这是一个参考工业级标准设计的分布式异步 RPC 通信框架。它解决了分布式系统中服务发现、负载均衡、高效序列化以及网络 I/O
解耦等核心难题。通过整合 Protobuf 序列化协议与 ZooKeeper 服务治理中心，实现了高性能的服务端点间远程调用。

---


## 🎥 核心场景演示：RiverRPC传输Multi-Agent 德州扑克博弈推演数据

https://github.com/user-attachments/assets/9399244d-4a72-4183-b373-8984d3b31641



## 🌟 核心特性与架构亮点

### 1. 高性能网络底层引擎
* Multi-Reactor 模型： 基于 Muduo 网络库实现，采用 one loop per thread 设计模式。
* I/O 多路复用： 底层使用 epoll 触发机制，配合非阻塞 I/O 和线程池，实现网络 I/O 读写与业务计算逻辑的完全解耦。

### 2.自研私有 RPC 协议
* 序列化： 采用 Google Protobuf 替代传统 JSON/XML，网络带宽占用降低约 40%，具备极高的解析速度。
* 协议设计： 自定义二进制报文头（包含 HeaderLen, ServiceName, MethodName, ArgsLen），有效解决 TCP 字节流传输中的粘包与半包问题。

### 3. 结构化输出的 100% 绝对控制
* 动态注册与发现： 集成 ZooKeeper 作为配置中心。服务提供者启动时自动创建临时节点，利用 ZK的存活感知机制实现故障自动剔除（故障感知延迟 < 5s）。
* 性能优化： 引入服务节点本地缓存机制，规避了高并发场景下频繁查询 ZK 带来的网络瓶颈与限流雪崩风险。

---

## 📁 项目结构
```plaintext
mprpc/
├── bin/ # 可执行文件
├── example/ # 使用示例（如 Callee/Caller 示例代码）
├── lib/ # 编译生成的静态库
├── src/ # 核心源代码
│ ├── include/ # 头文件
│ └── ... # 协议处理、RPC 框架类、ZooKeeper 封装
├── test/ # 自动化压力测试脚本
└── autobuild.sh # 一键编译脚本
```
## 🚀 快速开始

> **注意：** 本框架深度依赖 `Protobuf` 序列化协议与 `ZooKeeper` 服务治理中心，请在编译前确保以下环境已就绪。

### 1. 🛠️ 环境依赖搭建
#### **A. 安装 Protobuf (IDL 编译器与开发库)**
```bash
# 更新源并安装编译器及开发头文件
sudo apt-get update
sudo apt-get install -y protobuf-compiler libprotobuf-dev
```
#### **B. 安装并配置 ZooKeeper (服务端与 C 客户端库)**
```bash
# 1. 下载并解压源码包
wget https://archive.apache.org/dist/zookeeper/zookeeper-3.4.10/zookeeper-3.4.10.tar.gz
tar -zxvf zookeeper-3.4.10.tar.gz

# 2. 基础配置
cd zookeeper-3.4.10/conf
cp zoo_sample.cfg zoo.cfg 

# 3. 编译安装 C 客户端接口 (框架通信核心依赖)
cd ../src/c
./configure
make
sudo make install
```

### 2. 🏗️ 项目编译
> 框架采用 CMake 构建系统，提供了一键编译脚本以简化构建流程。
```bash
#克隆仓库
git clone https://github.com/你的用户名/mprpc.git
cd mprpc

执行一键编译脚本（自动创建 bin/ 目录并生成可执行文件）
bash autobuild.sh
```
### 3.🎬 运行实例演示
> 请按照 “注册中心 -> 服务端 -> 客户端” 的顺序启动，以确保服务发现链路正常工作
#### **STEP 1: 启动 ZooKeeper 注册中心**
```bash
进入 Zookeeper 根目录
bin/zkServer.sh start
```


#### **STEP 2: 启动服务提供者 (Provider)**
```bash
cd mprpc/bin
./provider -i test.conf
```

#### **STEP 3: 运行服务消费者 (Consumer)**
```bash
cd mprpc/bin
./consumer -i test.conf
```

