// ex2：on-order facility（按单设施）—— 带标签(Key)的"下单 → 按单响应"
//
// 在普通流水线里，数据只是单向流动。但有时你需要"问一个问题、拿到对应的回答"，
// 而且可能同时有多个请求在途，需要能区分哪个回答对应哪个请求。
// on-order facility 就是干这件事的：它接收带标签(Key)的"订单"，
// 对每个订单产出带同样标签的"响应"。
//
// 图：orders（下单） → facility（按单处理） → print（打印响应）

#include <tm_kit/infra/WithTimeData.hpp>
#include <tm_kit/infra/RealTimeApp.hpp>
#include <tm_kit/infra/Environments.hpp>
#include <tm_kit/infra/TerminationController.hpp>
#include <tm_kit/infra/DeclarativeGraph.hpp>

#include <tm_kit/basic/SpdLoggingComponent.hpp>
#include <tm_kit/basic/IntIDComponent.hpp>
#include <tm_kit/basic/real_time_clock/ClockComponent.hpp>

#include <sstream>

using namespace dev::cd606::tm;

int main() {
    using Env = infra::Environment<
        infra::CheckTimeComponent<false>
        , infra::TrivialExitControlComponent
        , basic::TimeComponentEnhancedWithSpdLogging<basic::real_time_clock::ClockComponent, false>
        , basic::IntIDComponent<uint32_t>   // 提供"生成唯一标签(id)"的能力
    >;
    using M = infra::RealTimeApp<Env>;
    using R = infra::AppRunner<M>;

    Env env;
    R r(&env);

    // 一个"按单设施"：把普通函数（订单 → 结果）提升成 facility。
    // 它接收 Key<int>（带标签的订单），返回带同样标签的结果。
    auto facility = M::liftPureOnOrderFacility<int>([](int order) { return order * order; });

    infra::DeclarativeGraph<R>("", {
        // importer：每隔 500ms 下一张"订单"（一个带唯一标签的整数）
        {"orders", [](Env *env) -> std::tuple<bool, M::Data<M::Key<int>>> {
            static int n = 0;
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            return { true, M::InnerData<M::Key<int>>{ env, { env->now(), M::keyify(n++), false } } };
        }}
        // facility 作为一个节点声明
        , {"facility", facility}
        // exporter：收到带标签的响应 KeyedData<int,int>，打印"订单 → 结果"
        , {"print", [](M::InnerData<M::KeyedData<int,int>> &&x) {
            std::ostringstream oss;
            oss << "订单 " << x.timedData.value.key.key()
                << " → 结果 " << x.timedData.value.data;
            x.environment->log(infra::LogLevel::Info, oss.str());
        }}
        // 边：orders → facility → print（三段式，中间穿过 facility）
        , {"orders", "facility", "print"}
    })(r);

    r.finalize();
    infra::terminationController(infra::TerminateAfterDuration { std::chrono::seconds(3) });

    return 0;
}
