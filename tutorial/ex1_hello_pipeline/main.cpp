// ex1：最小的数据流 —— importer(导入节点) → action(动作节点) → exporter(导出节点)
//
// 这是 TM Kit 数据流图的"hello world"。它展示了三种核心节点：
//   ① importer（导入节点）：没有上游，只产出数据，把图外世界的数据"引入"图中
//   ② action  （动作节点）：有上游也有下游，负责变换数据
//   ③ exporter（导出节点）：没有下游，只消费数据，把数据"送出"图外（打印、写文件等）
//
// 数据沿"边"从上游流向下游：numbers → doubleIt → print

#include <tm_kit/infra/WithTimeData.hpp>
#include <tm_kit/infra/RealTimeApp.hpp>
#include <tm_kit/infra/Environments.hpp>
#include <tm_kit/infra/TerminationController.hpp>
#include <tm_kit/infra/DeclarativeGraph.hpp>

#include <tm_kit/basic/SpdLoggingComponent.hpp>
#include <tm_kit/basic/real_time_clock/ClockComponent.hpp>

#include <sstream>

using namespace dev::cd606::tm;

int main() {
    // 环境：承载时钟、日志等能力。这里用"实时时钟"。
    using Env = infra::Environment<
        infra::CheckTimeComponent<false>
        , infra::TrivialExitControlComponent
        , basic::TimeComponentEnhancedWithSpdLogging<basic::real_time_clock::ClockComponent, false>
    >;
    using M = infra::RealTimeApp<Env>;   // 实时运行模式
    using R = infra::AppRunner<M>;       // 负责注册节点、连边、校验、启动图

    Env env;
    R r(&env);

    // 用 DeclarativeGraph（声明式）一次性描述整张图：先列节点，再列边。
    infra::DeclarativeGraph<R>("", {
        // ① importer：每隔 500ms 产生一个递增的整数。
        //    M::InnerData<int> = { 环境指针, { 时间戳, 数值, final标记 } }
        {"numbers", [](Env *env) -> std::tuple<bool, M::Data<int>> {
            static int n = 0;
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            return { true, M::InnerData<int>{ env, { env->now(), (n++), false } } };
        }}
        // ② action：把输入 ×2。liftPure 把一个普通函数"提升"成图中的动作节点。
        , {"doubleIt", M::liftPure<int>([](int x) { return x * 2; })}
        // ③ exporter：把数据送出图外（这里只是打印一行日志）。
        , {"print", [](M::InnerData<int> &&x) {
            std::ostringstream oss;
            oss << "收到翻倍后的数字：" << x.timedData.value;
            x.environment->log(infra::LogLevel::Info, oss.str());
        }}
        // 两条边：numbers → doubleIt → print
        , {"numbers", "doubleIt"}
        , {"doubleIt", "print"}
    })(r);

    // finalize()：校验图（输入是否都连上、有没有非法环），然后启动图。
    r.finalize();
    // 实时模式下 finalize() 会立即返回、图在后台自己跑；这里阻塞 3 秒后结束进程。
    infra::terminationController(infra::TerminateAfterDuration { std::chrono::seconds(3) });

    return 0;
}
