// ex3：连接与分支 —— 一个 source 接到多个下游
//
// 图的连接里有一个最容易踩的坑：一个 Source（数据源头句柄）只能被 std::move 一次。
// 要把它接到多个下游，前 N-1 次必须先 source.clone()，最后一次才 std::move。
//
// 本程序演示：一个 importer 同时喂两个 action（×2 和 ×3），各自接到一个 exporter。

#include <tm_kit/infra/WithTimeData.hpp>
#include <tm_kit/infra/RealTimeApp.hpp>
#include <tm_kit/infra/Environments.hpp>
#include <tm_kit/infra/TerminationController.hpp>

#include <tm_kit/basic/SpdLoggingComponent.hpp>
#include <tm_kit/basic/real_time_clock/ClockComponent.hpp>

#include <sstream>
#include <iostream>

using namespace dev::cd606::tm;

int main() {
    using Env = infra::Environment<
        infra::CheckTimeComponent<false>
        , infra::TrivialExitControlComponent
        , basic::TimeComponentEnhancedWithSpdLogging<basic::real_time_clock::ClockComponent, false>
    >;
    using M = infra::RealTimeApp<Env>;
    using R = infra::AppRunner<M>;

    Env env;
    R r(&env);

    // ① 造节点
    auto importer = M::constFirstPushImporter<int>(42);          // 推一个常量 42
    auto doubleIt = M::liftPure<int>([](int x) { return x * 2; }); // 分支一：×2
    auto tripleIt = M::liftPure<int>([](int x) { return x * 3; }); // 分支二：×3
    auto print2 = M::pureExporter<int>([](int &&d) {
        std::cerr << "×2 分支：" << d << std::endl;
    });
    auto print3 = M::pureExporter<int>([](int &&d) {
        std::cerr << "×3 分支：" << d << std::endl;
    });

    // ② 注册节点
    r.registerImporter("numbers", importer);
    r.registerAction("doubleIt", doubleIt);
    r.registerAction("tripleIt", tripleIt);
    r.registerExporter("print2", print2);
    r.registerExporter("print3", print3);

    // ③ 连边：numbers 一个 source 接两个下游。
    // ③ 连边：先转成 Source / Sink 句柄，再 connect
    auto src  = r.importerAsSource(importer);   // 转成 Source（numbers 的输出端）
    auto dIn  = r.actionAsSink(doubleIt);       // 转成 Sink（doubleIt 的输入端）
    auto dOut = r.actionAsSource(doubleIt);     // 转成 Source（doubleIt 的输出端）
    auto p2   = r.exporterAsSink(print2);       // 转成 Sink（print2 的输入端）
    auto tIn  = r.actionAsSink(tripleIt);       // 转成 Sink（tripleIt 的输入端）
    auto tOut = r.actionAsSource(tripleIt);     // 转成 Source（tripleIt 的输出端）
    auto p3   = r.exporterAsSink(print3);       // 转成 Sink（print3 的输入端）
    // 分支一用 clone()（源还能再用），分支二用 std::move（最后一次用掉源）
    r.connect(src.clone(), dIn);
    r.connect(std::move(dOut), p2);
    r.connect(std::move(src), tIn);
    r.connect(std::move(tOut), p3);

    // ④ 校验、启动
    r.finalize();
    infra::terminationController(infra::TerminateAfterDuration { std::chrono::seconds(2) });

    return 0;
}
