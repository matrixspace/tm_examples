// ex7：贯穿回顾 —— 一个图用上所有节点类型
//
// 这条流水线依次经过四种节点：
//   numbers(importer) → double(action) → makeOrder(action) → square(facility) → print(exporter)
//   导入整数 → ×2 → 包装成带标签的订单 Key<int> → 按单求平方 → 打印"订单 → 结果"
//
// 用到的接口：
//   造节点   M::uniformSimpleImporter / M::liftPure / M::liftPureOnOrderFacility / M::simpleExporter
//   注册     r.registerImporter / r.registerAction / r.registerOnOrderFacility / r.registerExporter
//   连边     r.execute（action 链）、r.placeOrderWithFacility（facility）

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
        , basic::IntIDComponent<uint32_t>   // 生成 Key 的唯一 id
    >;
    using M = infra::RealTimeApp<Env>;
    using R = infra::AppRunner<M>;

    Env env;
    R r(&env);

    // ① importer：每隔 500ms 产出一个递增整数
    auto numbers = M::uniformSimpleImporter<int>(
        [](Env *env) -> std::tuple<bool, M::Data<int>> {
            static int n = 0;
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            return { true, M::InnerData<int>{ env, { env->now(), (n++), false } } };
        });
    // ② action：把整数翻倍
    auto doubleIt = M::liftPure<int>([](int x) { return x * 2; });
    // ③ action：把翻倍后的整数包装成带标签的订单 Key<int>
    auto makeOrder = M::liftPure<int>([](int x) { return M::Key<int>(x); });
    // ④ facility：按单求平方（订单 → 带同标签的响应）
    auto square = M::liftPureOnOrderFacility<int>([](int order) { return order * order; });
    // ⑤ exporter：打印"订单 → 结果"
    auto print = M::simpleExporter<M::KeyedData<int,int>>(
        [](M::InnerData<M::KeyedData<int,int>> &&x) {
            std::ostringstream oss;
            oss << "订单 " << x.timedData.value.key.key()
                << " → 结果 " << x.timedData.value.data;
            x.environment->log(infra::LogLevel::Info, oss.str());
        });

    // 注册（起名）
    r.registerImporter("numbers", numbers);
    r.registerAction("double", doubleIt);
    r.registerAction("makeOrder", makeOrder);
    r.registerOnOrderFacility("square", square);
    r.registerExporter("print", print);

    // 连边：numbers → double → makeOrder → square(facility) → print
    auto doubled = r.execute(doubleIt, r.importerAsSource(numbers));       // action 链
    auto orders = r.execute(makeOrder, std::move(doubled));                // action 链
    r.placeOrderWithFacility(                                             // facility
        std::move(orders)                                                 // 订单源
        , square                                                          // 按单设施
        , r.exporterAsSink(print)                                         // 响应去向
    );

    r.finalize();
    infra::terminationController(infra::TerminateAfterDuration { std::chrono::seconds(3) });

    return 0;
}
