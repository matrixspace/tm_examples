// ex7：贯穿回顾 —— 一个图用上所有节点类型，以及 action 的多种输入/输出形式
//
// 主流水线（数字 → 订单 → 平方）：
//   numbers(importer) → expand(liftMulti 多输出) → onlyEven(liftMaybe 可能不产出)
//   → makeKey(liftPure 单入单出) → square(facility) → print(exporter)
//
// 多输入 / 多输出分支：
//   tags(importer: string) 与 numbers(clone: int) 汇入 merge(liftPure2 多输入)，
//   再经 classify(liftPure 返回 variant 多输出) 分流到 printInt / printStr 两个 exporter。
//
// 用到的接口：
//   造节点   M::uniformSimpleImporter / M::liftPure / M::liftMaybe / M::liftMulti /
//            M::liftPure2 / M::liftPureOnOrderFacility / M::simpleExporter
//   注册     r.registerXxx
//   连边     r.connect（action 之间的边）、r.execute（多输入逐路接）、
//            r.connect_2_0 / r.connect_2_1（variant 输出分流）、r.placeOrderWithFacility（facility）

#include <tm_kit/infra/WithTimeData.hpp>
#include <tm_kit/infra/RealTimeApp.hpp>
#include <tm_kit/infra/Environments.hpp>
#include <tm_kit/infra/TerminationController.hpp>

#include <tm_kit/basic/SpdLoggingComponent.hpp>
#include <tm_kit/basic/IntIDComponent.hpp>
#include <tm_kit/basic/real_time_clock/ClockComponent.hpp>

#include <sstream>
#include <iostream>
#include <vector>
#include <variant>
#include <optional>
#include <string>

using namespace dev::cd606::tm;

int main() {
    using Env = infra::Environment<
        infra::CheckTimeComponent<false>
        , infra::TrivialExitControlComponent
        , basic::TimeComponentEnhancedWithSpdLogging<basic::real_time_clock::ClockComponent, false>
        , basic::IntIDComponent<uint32_t>
    >;
    using M = infra::RealTimeApp<Env>;
    using R = infra::AppRunner<M>;

    Env env;
    R r(&env);

    // —— 数据源 ——
    // importer：每 500ms 产出一个递增整数 n
    auto numbers = M::uniformSimpleImporter<int>(
        [](Env *env) -> std::tuple<bool, M::Data<int>> {
            static int n = 0;
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            return { true, M::InnerData<int>{ env, { env->now(), (n++), false } } };
        });
    // importer：每 1s 产出一个字符串标签
    auto tags = M::uniformSimpleImporter<std::string>(
        [](Env *env) -> std::tuple<bool, M::Data<std::string>> {
            static int n = 0;
            std::this_thread::sleep_for(std::chrono::seconds(1));
            return { true, M::InnerData<std::string>{ env, { env->now(), "tag-" + std::to_string(n++), false } } };
        });

    // —— 主流水线的 action ——
    // liftMulti：一次产出多个（{x, x+10}），下游逐条收到
    auto expand = M::liftMulti<int>([](int x) { return std::vector<int>{ x, x + 10 }; });
    // liftMaybe：只保留偶数（奇数不产出）
    auto onlyEven = M::liftMaybe<int>([](int x) -> std::optional<int> {
        return (x % 2 == 0) ? std::optional<int>{ x } : std::nullopt;
    });
    // liftPure：包装成带标签的订单 Key<int>
    auto makeKey = M::liftPure<int>([](int x) { return M::Key<int>(x); });
    // facility：按单求平方
    auto square = M::liftPureOnOrderFacility<int>([](int order) { return order * order; });

    // —— 多输入 / 多输出分支的 action ——
    // liftPure2（多输入）：把 int 流和 string 流合并成 string（输入是 std::variant<int,std::string>）
    auto merge = M::liftPure2<int, std::string>(
        [](std::variant<int, std::string> v) -> std::string {
            if (std::holds_alternative<int>(v)) return "num " + std::to_string(std::get<int>(v));
            else return std::get<std::string>(v);
        });
    // liftPure 返回 variant（多输出）：按内容把 string 分成 int 或 string
    auto classify = M::liftPure<std::string>([](std::string s) -> std::variant<int, std::string> {
        if (s.rfind("num ", 0) == 0) return std::stoi(s.substr(4));
        else return s;
    });

    // —— exporter ——
    auto print = M::simpleExporter<M::KeyedData<int,int>>(
        [](M::InnerData<M::KeyedData<int,int>> &&x) {
            std::ostringstream oss;
            oss << "订单 " << x.timedData.value.key.key()
                << " → 结果 " << x.timedData.value.data;
            x.environment->log(infra::LogLevel::Info, oss.str());
        });
    auto printInt = M::simpleExporter<int>(
        [](M::InnerData<int> &&x) {
            std::ostringstream oss;
            oss << "整数分支：" << x.timedData.value;
            x.environment->log(infra::LogLevel::Info, oss.str());
        });
    auto printStr = M::simpleExporter<std::string>(
        [](M::InnerData<std::string> &&x) {
            std::ostringstream oss;
            oss << "字符串分支：" << x.timedData.value;
            x.environment->log(infra::LogLevel::Info, oss.str());
        });

    // —— 注册 ——
    r.registerImporter("numbers", numbers);
    r.registerImporter("tags", tags);
    r.registerAction("expand", expand);
    r.registerAction("onlyEven", onlyEven);
    r.registerAction("makeKey", makeKey);
    r.registerOnOrderFacility("square", square);
    r.registerAction("merge", merge);
    r.registerAction("classify", classify);
    r.registerExporter("print", print);
    r.registerExporter("printInt", printInt);
    r.registerExporter("printStr", printStr);

    // —— 连边（先转 Source / Sink 句柄，再 connect）——
    // 主流水线：numbers → expand → onlyEven → makeKey → square(facility) → print
    auto numbersSrc = r.importerAsSource(numbers);
    auto numbersForMerge = numbersSrc.clone();         // 给多输入分支用
    auto expandIn  = r.actionAsSink(expand);
    auto expandOut = r.actionAsSource(expand);
    auto evenIn    = r.actionAsSink(onlyEven);
    auto evenOut   = r.actionAsSource(onlyEven);
    auto keyIn     = r.actionAsSink(makeKey);
    auto keyOut    = r.actionAsSource(makeKey);
    auto printIn   = r.exporterAsSink(print);
    r.connect(std::move(numbersSrc), expandIn);
    r.connect(std::move(expandOut), evenIn);
    r.connect(std::move(evenOut), keyIn);
    r.placeOrderWithFacility(std::move(keyOut), square, printIn);

    // 多输入分支：numbers 与 tags 汇入 merge（逐路接）
    auto mergeOut = r.execute(merge, std::move(numbersForMerge));   // 第 0 路：int
    r.execute(merge, r.importerAsSource(tags));                     // 第 1 路：string

    // 多输出分支：classify 的输出是 variant，按类型分流到两个 exporter
    auto classifyIn  = r.actionAsSink(classify);
    auto classifyOut = r.actionAsSource(classify);
    r.connect(std::move(mergeOut), classifyIn);
    r.connect_2_0(classifyOut.clone(), r.exporterAsSink(printInt));  // 分支 0 → int
    r.connect_2_1(std::move(classifyOut), r.exporterAsSink(printStr)); // 分支 1 → string

    r.finalize();
    infra::terminationController(infra::TerminateAfterDuration { std::chrono::seconds(3) });

    return 0;
}
