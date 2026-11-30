// ex6：用 Graphviz 把图"画"出来
//
// AppRunner::writeGraphVizDescription 可以把整张图输出成 Graphviz 的 DOT 文本，
// 再用 dot 工具渲染成图片，直观看到节点和边。
//
// 运行后会在当前目录生成 ex6_graph.dot，可执行：
//   dot -Tpng ex6_graph.dot -o ex6_graph.png

#include <tm_kit/infra/WithTimeData.hpp>
#include <tm_kit/infra/RealTimeApp.hpp>
#include <tm_kit/infra/Environments.hpp>

#include <tm_kit/basic/SpdLoggingComponent.hpp>
#include <tm_kit/basic/real_time_clock/ClockComponent.hpp>

#include <fstream>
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

    // 还是那个 numbers → doubleIt → print 的图（低层 register + connect）
    auto importer = M::constFirstPushImporter<int>(42);
    auto doubleIt = M::liftPure<int>([](int x) { return x * 2; });
    auto printer = M::pureExporter<int>([](int &&d) { (void)d; });

    r.registerImporter("numbers", importer);
    r.registerAction("doubleIt", doubleIt);
    r.registerExporter("print", printer);
    auto numbersSrc = r.importerAsSource(importer);   // 转成 Source（numbers 的输出端）
    auto doubleIn   = r.actionAsSink(doubleIt);       // 转成 Sink（doubleIt 的输入端）
    auto doubleOut  = r.actionAsSource(doubleIt);     // 转成 Source（doubleIt 的输出端）
    auto printIn    = r.exporterAsSink(printer);      // 转成 Sink（print 的输入端）
    r.connect(std::move(numbersSrc), doubleIn);
    r.connect(std::move(doubleOut), printIn);

    // 把图写成 DOT 文本（finalize 之前调用即可）
    std::ofstream ofs("ex6_graph.dot");
    r.writeGraphVizDescription(ofs, "ex6_graph");
    ofs.close();

    std::cerr << "已生成 ex6_graph.dot，可执行：dot -Tpng ex6_graph.dot -o ex6_graph.png\n";

    return 0;
}
