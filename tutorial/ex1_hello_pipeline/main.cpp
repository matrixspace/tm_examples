// ex1：最小的数据流 —— importer(导入节点) → action(动作节点) → exporter(导出节点)
//
// 这是 TM Kit 数据流图的"hello world"。它用最底层的接口，一步步展示：
//   ① 造节点：M::uniformSimpleImporter / M::liftPure / M::simpleExporter
//   ② 注册节点：r.registerImporter / r.registerAction / r.registerExporter
//   ③ 连边：先转成 Source / Sink 句柄，再 r.connect
//   ④ 启动：r.finalize() + terminationController
//
// 数据沿"边"从上游流向下游：numbers → doubleIt → print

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
    // 环境：承载时钟、日志等能力。这里用"实时时钟"。
    using Env = infra::Environment<
        infra::CheckTimeComponent<false>
        , infra::TrivialExitControlComponent
        , basic::TimeComponentEnhancedWithSpdLogging<basic::real_time_clock::ClockComponent, false>
    >;
    using M = infra::RealTimeApp<Env>;   // 实时运行模式
    using R = infra::AppRunner<M>;       // 组图中枢：注册、连边、校验、启动

    Env env;
    R r(&env);

    // ① 造节点
    // importer：每隔 500ms 产出一个递增整数。回调返回 (是否继续, 数据包)。
    //   M::InnerData<int> = { 环境指针, { 时间戳, 数值, final标记 } }
    auto importer = M::uniformSimpleImporter<int>([](Env *env) -> std::tuple<bool, M::Data<int>> {
        static int n = 0;
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        return { true, M::InnerData<int>{ env, { env->now(), (n++), false } } };
    });
    // action：把输入 ×2。liftPure 把一个普通函数"提升"成动作节点。
    auto doubleIt = M::liftPure<int>([](int x) { return x * 2; });
    // exporter：把数据送出图外（打印日志）。simpleExporter 的回调收到整个数据包。
    auto printer = M::simpleExporter<int>([](M::InnerData<int> &&x) {
        std::ostringstream oss;
        oss << "收到翻倍后的数字：" << x.timedData.value;
        x.environment->log(infra::LogLevel::Info, oss.str());
    });

    // ② 注册节点（起名，供出图/查找）
    r.registerImporter("numbers", importer);
    r.registerAction("doubleIt", doubleIt);
    r.registerExporter("print", printer);

    // ③ 连边：先转成 Source / Sink 句柄，再 connect
    auto numbersSrc = r.importerAsSource(importer);   // 转成 Source（numbers 的输出端）
    auto doubleIn   = r.actionAsSink(doubleIt);       // 转成 Sink（doubleIt 的输入端）
    auto doubleOut  = r.actionAsSource(doubleIt);     // 转成 Source（doubleIt 的输出端）
    auto printIn    = r.exporterAsSink(printer);      // 转成 Sink（print 的输入端）
    r.connect(std::move(numbersSrc), doubleIn);       // numbers → doubleIt
    r.connect(std::move(doubleOut), printIn);         // doubleIt → print

    // ④ 校验图、启动图
    r.finalize();
    // 实时模式下 finalize() 会立即返回、图在后台自己跑；这里阻塞 3 秒后结束进程。
    infra::terminationController(infra::TerminateAfterDuration { std::chrono::seconds(3) });

    return 0;
}
