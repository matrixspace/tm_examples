// ex2：on-order facility（按单设施）—— 带标签(Key)的"下单 → 响应"
//
// 普通流水线里数据单向流动。但有时你要"问一个问题、拿到对应的回答"，且多个请求
// 同时在途，需要能区分哪个回答对应哪个请求。按单设施接收带标签(Key)的"订单"，
// 对每个订单产出带同样标签的"响应"。
//
// 低层接口用法：
//   ① M::liftPureOnOrderFacility 把普通函数提升成 facility
//   ② r.registerOnOrderFacility 注册 facility
//   ③ r.placeOrderWithFacility 把订单源接到 facility、响应接到 exporter

#include <tm_kit/infra/WithTimeData.hpp>
#include <tm_kit/infra/RealTimeApp.hpp>
#include <tm_kit/infra/Environments.hpp>
#include <tm_kit/infra/TerminationController.hpp>

#include <tm_kit/basic/SpdLoggingComponent.hpp>
#include <tm_kit/basic/IntIDComponent.hpp>
#include <tm_kit/basic/real_time_clock/ClockComponent.hpp>

#include <sstream>
#include <iostream>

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

    // ① 造节点
    // 一个"按单设施"：把普通函数（订单 → 结果）提升成 facility。
    auto facility = M::liftPureOnOrderFacility<int>([](int order) { return order * order; });
    // 订单 importer：每隔 500ms 下一张"订单"（一个带唯一标签 Key<int> 的整数）
    auto ordersImporter = M::uniformSimpleImporter<M::Key<int>>(
        [](Env *env) -> std::tuple<bool, M::Data<M::Key<int>>> {
            static int n = 0;
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            return { true, M::InnerData<M::Key<int>>{ env, { env->now(), M::keyify(n++), false } } };
        });
    // 响应 exporter：收到带标签的响应 KeyedData<int,int>
    auto printer = M::simpleExporter<M::KeyedData<int,int>>(
        [](M::InnerData<M::KeyedData<int,int>> &&x) {
            std::ostringstream oss;
            oss << "订单 " << x.timedData.value.key.key()
                << " → 结果 " << x.timedData.value.data;
            x.environment->log(infra::LogLevel::Info, oss.str());
        });

    // ② 注册节点
    r.registerOnOrderFacility("facility", facility);
    r.registerImporter("orders", ordersImporter);
    r.registerExporter("print", printer);

    // ③ 连边：订单源 → facility → 响应去向（placeOrderWithFacility 一条龙接好）
    r.placeOrderWithFacility(
        r.importerAsSource(ordersImporter)   // Source<Key<int>>：订单
        , facility                           // 按单设施
        , r.exporterAsSink(printer)          // Sink<KeyedData<int,int>>：响应
    );

    // ④ 校验、启动
    r.finalize();
    infra::terminationController(infra::TerminateAfterDuration { std::chrono::seconds(3) });

    return 0;
}
