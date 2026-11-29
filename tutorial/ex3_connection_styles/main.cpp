// ex3：图连接的两种写法 —— 命令式(imperative) vs 声明式(declarative)
//
// TM Kit 里同一个图可以用两种风格搭建，结果完全等价：
//   命令式：一步步 register / execute / connect，像"接线"
//   声明式：用 DeclarativeGraph 一次性写出 { 节点集合, 边集合 }，像"画电路图"
//
// 本程序按命令行参数选择其中一种风格，都搭建同一个图：
//   numbers(推送一个常量 42) → doubleIt(×2) → print(打印)

#include <tm_kit/infra/WithTimeData.hpp>
#include <tm_kit/infra/RealTimeApp.hpp>
#include <tm_kit/infra/Environments.hpp>
#include <tm_kit/infra/TerminationController.hpp>
#include <tm_kit/infra/DeclarativeGraph.hpp>

#include <tm_kit/basic/SpdLoggingComponent.hpp>
#include <tm_kit/basic/real_time_clock/ClockComponent.hpp>

#include <sstream>
#include <iostream>

using namespace dev::cd606::tm;

using Env = infra::Environment<
    infra::CheckTimeComponent<false>
    , infra::TrivialExitControlComponent
    , basic::TimeComponentEnhancedWithSpdLogging<basic::real_time_clock::ClockComponent, false>
>;
using M = infra::RealTimeApp<Env>;
using R = infra::AppRunner<M>;

// 三个节点（两种风格共用同一套节点对象）
static auto makeImporter() { return M::constFirstPushImporter<int>(42); }
static auto makeDoubleIt() { return M::liftPure<int>([](int x) { return x * 2; }); }
static auto makePrinter() {
    return M::pureExporter<int>([](int &&d) {
        // 注意：pureExporter 的回调收不到 environment 指针，所以这里用一个静态日志。
        std::ostringstream oss;
        oss << "结果：" << d;
        // 直接打到标准错误，避免依赖 environment。
        std::cerr << oss.str() << std::endl;
    });
}

// 风格一：命令式。先注册节点，再用 execute/connect 把 source 接到 sink。
void buildImperative() {
    Env env;
    R r(&env);

    auto importer = makeImporter();
    auto doubleIt = makeDoubleIt();
    auto printer = makePrinter();

    // importItem 得到"数据源头"句柄（并给 importer 命名），
    // execute 把一个动作接上去得到新的源头（并给 action 命名），
    // exporterAsSink 得到"数据去向"句柄（并给 exporter 命名），
    // connect 把源头和去向连起来成为一条边。
    auto src = r.execute("doubleIt", doubleIt, r.importItem("numbers", importer));
    r.connect(std::move(src), r.exporterAsSink("print", printer));

    r.finalize();
    infra::terminationController(infra::TerminateAfterDuration { std::chrono::seconds(2) });
}

// 风格二：声明式。一次性列出节点和边。
void buildDeclarative() {
    Env env;
    R r(&env);

    auto importer = makeImporter();
    auto doubleIt = makeDoubleIt();
    auto printer = makePrinter();

    infra::DeclarativeGraph<R>("", {
        {"numbers", importer}
        , {"doubleIt", doubleIt}
        , {"print", printer}
        , {"numbers", "doubleIt"}   // 边：numbers → doubleIt
        , {"doubleIt", "print"}     // 边：doubleIt → print
    })(r);

    r.finalize();
    infra::terminationController(infra::TerminateAfterDuration { std::chrono::seconds(2) });
}

int main(int argc, char **argv) {
    std::string mode = (argc >= 2) ? argv[1] : "declarative";
    if (mode == "imperative") {
        buildImperative();
    } else if (mode == "declarative") {
        buildDeclarative();
    } else {
        std::cerr << "Usage: ex3_connection_styles [imperative|declarative]\n";
        return 1;
    }
    return 0;
}
