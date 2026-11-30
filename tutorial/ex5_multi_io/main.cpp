// ex5：多输入 / 多输出的建模方式（低层接口）
//
// TM Kit 里：
//   多个输入  → 用 std::variant 建模（几路输入到达时刻不同，每次只面对其中一路）
//   多个输出  → 用 std::tuple / 结构体建模（几路输出通常是同时产生的）
//   同类型多输出 → 用 liftMulti 产出 std::vector，下游会逐条收到
//
// 按命令行参数选择演示：
//   multi_output —— liftMulti：一个动作产出多个同类型结果
//   tuple_output —— 一个动作产出一个 tuple（多个输出打包）
//   multi_input  —— kleisli2：一个动作接收两个不同类型输入（内部是 std::variant）

#include <tm_kit/infra/WithTimeData.hpp>
#include <tm_kit/infra/RealTimeApp.hpp>
#include <tm_kit/infra/Environments.hpp>
#include <tm_kit/infra/TerminationController.hpp>

#include <tm_kit/basic/SpdLoggingComponent.hpp>
#include <tm_kit/basic/real_time_clock/ClockComponent.hpp>

#include <sstream>
#include <iostream>
#include <vector>
#include <variant>
#include <tuple>

using namespace dev::cd606::tm;

using Env = infra::Environment<
    infra::CheckTimeComponent<false>
    , infra::TrivialExitControlComponent
    , basic::TimeComponentEnhancedWithSpdLogging<basic::real_time_clock::ClockComponent, false>
>;
using M = infra::RealTimeApp<Env>;
using R = infra::AppRunner<M>;

// liftMulti：一个动作产出 std::vector<int>，下游 exporter 逐条收到每个元素。
void runMultiOutput() {
    Env env;
    R r(&env);

    auto importer = M::constFirstPushImporter<int>(5);
    // 产出 {5, 50, 500} 三个结果
    auto expand = M::liftMulti<int>([](int x) { return std::vector<int>{ x, x * 10, x * 100 }; });
    auto print = M::simpleExporter<int>([](M::InnerData<int> &&x) {
        std::ostringstream oss; oss << "收到元素：" << x.timedData.value;
        x.environment->log(infra::LogLevel::Info, oss.str());
    });

    r.registerImporter("numbers", importer);
    r.registerAction("expand", expand);
    r.registerExporter("print", print);
    auto numSrc    = r.importerAsSource(importer);   // 转成 Source（numbers 的输出端）
    auto expandIn  = r.actionAsSink(expand);         // 转成 Sink（expand 的输入端）
    auto expandOut = r.actionAsSource(expand);       // 转成 Source（expand 的输出端）
    auto printIn   = r.exporterAsSink(print);        // 转成 Sink（print 的输入端）
    r.connect(std::move(numSrc), expandIn);
    r.connect(std::move(expandOut), printIn);

    r.finalize();
    infra::terminationController(infra::TerminateAfterDuration { std::chrono::seconds(2) });
}

// 多输出 = tuple：一个动作产出一个 std::tuple，下游节点收到整个 tuple。
void runTupleOutput() {
    Env env;
    R r(&env);

    auto importer = M::constFirstPushImporter<std::tuple<std::string, int>>({"abc", 10});
    auto print = M::simpleExporter<std::tuple<std::string, int>>(
        [](M::InnerData<std::tuple<std::string, int>> &&x) {
            std::ostringstream oss;
            oss << "字符串：" << std::get<0>(x.timedData.value)
                << "，整数：" << std::get<1>(x.timedData.value);
            x.environment->log(infra::LogLevel::Info, oss.str());
        });

    r.registerImporter("tuple", importer);
    r.registerExporter("print", print);
    auto tupleSrc = r.importerAsSource(importer);   // 转成 Source（tuple 的输出端）
    auto printIn  = r.exporterAsSink(print);        // 转成 Sink（print 的输入端）
    r.connect(std::move(tupleSrc), printIn);

    r.finalize();
    infra::terminationController(infra::TerminateAfterDuration { std::chrono::seconds(2) });
}

// 多输入 = variant：一个动作接收两个不同类型输入，内部建模成 std::variant。
// 用 kleisli2（数字后缀 2 = 输入路数），再通过多次 execute 把两个 source 接到同一动作。
void runMultiInput() {
    Env env;
    R r(&env);

    auto intImporter = M::constFirstPushImporter<int>(7);
    auto strImporter = M::constFirstPushImporter<std::string>("hello");

    // 接收 variant<int,std::string>，判断是哪一路到达，只打印、不向下游产出。
    auto handler = M::kleisli2<int, std::string>(
        [](M::InnerData<std::variant<int, std::string>> &&data) -> M::Data<int> {
            std::ostringstream oss;
            if (data.timedData.value.index() == 0) {
                oss << "整数输入：" << std::get<0>(data.timedData.value);
            } else {
                oss << "字符串输入：" << std::get<1>(data.timedData.value);
            }
            data.environment->log(infra::LogLevel::Info, oss.str());
            return std::nullopt;   // 不产出数据（这个动作只做演示）
        });
    auto emptyExporter = M::simpleExporter<int>([](M::InnerData<int> &&) {});

    r.registerImporter("intSource", intImporter);
    r.registerImporter("strSource", strImporter);
    r.registerAction("handler", handler);
    r.registerExporter("empty", emptyExporter);

    // 第一次 execute：把 intImporter 接到 handler 的第 0 路输入，得到 handler 的输出源头。
    auto out = r.execute(handler, r.importerAsSource(intImporter));
    // 第二次 execute：把 strImporter 接到 handler 的第 1 路输入。
    r.execute(handler, r.importerAsSource(strImporter));
    // 把 handler 的（空）输出接到 emptyExporter，让图完整。
    r.connect(std::move(out), r.exporterAsSink(emptyExporter));

    r.finalize();
    infra::terminationController(infra::TerminateAfterDuration { std::chrono::seconds(2) });
}

int main(int argc, char **argv) {
    std::string mode = (argc >= 2) ? argv[1] : "multi_output";
    if (mode == "multi_output") {
        runMultiOutput();
    } else if (mode == "tuple_output") {
        runTupleOutput();
    } else if (mode == "multi_input") {
        runMultiInput();
    } else {
        std::cerr << "Usage: ex5_multi_io [multi_output|tuple_output|multi_input]\n";
        return 1;
    }
    return 0;
}
