// ex4：同一份图，两种运行模式 —— 实时(RealTimeApp) vs 回测(TopDownSinglePassIterationApp)
//
// TM Kit 最大的卖点：业务图只写一遍，换一个"App 类型"就换一套执行语义。
//   实时模式：时间来自挂钟，多线程，图在后台持续跑
//   回测模式：时间来自数据自带的时间戳，单线程，把整段历史数据跑一遍
//
// 下面的 runLogic<R> 用模板对 App 类型参数化，两种模式共用同一份图（低层 register+connect）。
// 唯一的差别是数据源的时间窗口：实时用"现在"，回测用一段固定的历史时间。

#include <tm_kit/infra/WithTimeData.hpp>
#include <tm_kit/infra/RealTimeApp.hpp>
#include <tm_kit/infra/TopDownSinglePassIterationApp.hpp>
#include <tm_kit/infra/Environments.hpp>
#include <tm_kit/infra/TerminationController.hpp>

#include <tm_kit/basic/AppClockHelper.hpp>
#include <tm_kit/basic/IntIDComponent.hpp>
#include <tm_kit/basic/SpdLoggingComponent.hpp>
#include <tm_kit/basic/real_time_clock/ClockComponent.hpp>
#include <tm_kit/basic/top_down_single_pass_iteration_clock/ClockComponent.hpp>

#include <sstream>
#include <iostream>

using namespace dev::cd606::tm;

// 核心：同一份图，用模板对 App 类型参数化，实时/回测共用。
// start/end 是数据源的时间窗口，由调用方（实时/回测）各自给定。
template <class R>
void runLogic(
    R &r
    , typename R::EnvironmentType::TimePointType const &start
    , typename R::EnvironmentType::TimePointType const &end
) {
    using M = typename R::AppType;
    using EnvType = typename R::EnvironmentType;
    using ClockImporter = typename basic::AppClockHelper<M>::Importer;

    // importer：从 start 到 end，每秒产生一条字符串。
    // AppClockHelper 会根据 App 类型自动挑对应的时钟 importer（实时钟 / 回测钟）。
    auto importer = ClockImporter::template createRecurringClockImporter<std::string>(
        start
        , end
        , std::chrono::seconds(1)
        , [](typename EnvType::TimePointType const &tp) {
            return "tick " + infra::withtime_utils::localTimeString(tp);
        }
    );
    // action：给每条数据加个前缀
    auto addPrefix = M::template liftPure<std::string>([](std::string s) { return "data: " + s; });
    // exporter：打印
    auto print = M::template simpleExporter<std::string>(
        [](typename M::template InnerData<std::string> &&s) {
            std::ostringstream oss;
            oss << s.timedData.value;
            s.environment->log(infra::LogLevel::Info, oss.str());
        });

    r.registerImporter("clock", importer);
    r.registerAction("addPrefix", addPrefix);
    r.registerExporter("print", print);
    auto clockSrc  = r.importerAsSource(importer);   // 转成 Source（clock 的输出端）
    auto prefixIn  = r.actionAsSink(addPrefix);      // 转成 Sink（addPrefix 的输入端）
    auto prefixOut = r.actionAsSource(addPrefix);    // 转成 Source（addPrefix 的输出端）
    auto printIn   = r.exporterAsSink(print);        // 转成 Sink（print 的输入端）
    r.connect(std::move(clockSrc), prefixIn);
    r.connect(std::move(prefixOut), printIn);
}

// 实时模式：时间来自挂钟，数据窗口是"现在起 5 秒"。
void realTimeRun() {
    using Env = infra::Environment<
        infra::CheckTimeComponent<false>
        , infra::TrivialExitControlComponent
        , basic::TimeComponentEnhancedWithSpdLogging<basic::real_time_clock::ClockComponent, false>
    >;
    using M = infra::RealTimeApp<Env>;

    Env env;
    infra::AppRunner<M> r(&env);
    runLogic(r, env.now(), env.now() + std::chrono::seconds(5));
    r.finalize();  // 实时模式：启动图后立即返回
    infra::terminationController(infra::TerminateAfterDuration { std::chrono::seconds(6) });
}

// 回测模式：时间来自数据自带的时间戳，数据窗口是一段固定的历史时间。
void topDownRun() {
    using Env = infra::Environment<
        infra::CheckTimeComponent<true>
        , infra::FlagExitControlComponent
        , basic::TimeComponentEnhancedWithSpdLogging<
            basic::top_down_single_pass_iteration_clock::ClockComponent<std::chrono::system_clock::time_point>
            , false
        >
        , basic::IntIDComponent<uint32_t>
    >;
    using M = infra::TopDownSinglePassIterationApp<Env>;

    Env env;
    infra::AppRunner<M> r(&env);
    runLogic(
        r
        , infra::withtime_utils::parseLocalTime("2020-01-01T10:00:00")
        , infra::withtime_utils::parseLocalTime("2020-01-01T10:00:05")
    );
    r.finalize();  // 回测模式：跑完整遍后才返回
    infra::terminationController(infra::ImmediatelyTerminate {});
}

int main(int argc, char **argv) {
    std::string mode = (argc >= 2) ? argv[1] : "top_down";
    if (mode == "real_time") {
        realTimeRun();
    } else if (mode == "top_down") {
        topDownRun();
    } else {
        std::cerr << "Usage: ex4_two_modes [real_time|top_down]\n";
        return 1;
    }
    return 0;
}
