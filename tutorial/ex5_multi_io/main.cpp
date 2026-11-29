// ex5：多输入 / 多输出的建模方式
//
// TM Kit 里：
//   多个输入  → 用 std::variant 建模（因为几路输入到达的时刻不同，每次只面对其中一路）
//   多个输出  → 用 std::tuple / 结构体建模（因为几路输出通常是同时产生的）
//   同类型的多个输出 → 用 liftMulti 产出 std::vector，下游会逐条收到
//
// 本程序按命令行参数选择演示：
//   multi_output  —— liftMulti：一个动作产出多个同类型结果
//   tuple_output  —— dispatchTupleAction：把 tuple 拆成几路，分别接到不同下游
//   multi_input   —— kleisli2：一个动作接收两个不同类型输入（内部是 std::variant）

#include <tm_kit/infra/WithTimeData.hpp>
#include <tm_kit/infra/RealTimeApp.hpp>
#include <tm_kit/infra/Environments.hpp>
#include <tm_kit/infra/TerminationController.hpp>
#include <tm_kit/infra/DeclarativeGraph.hpp>

#include <tm_kit/basic/SpdLoggingComponent.hpp>
#include <tm_kit/basic/real_time_clock/ClockComponent.hpp>

#include <sstream>
#include <iostream>
#include <vector>
#include <variant>

using namespace dev::cd606::tm;

using Env = infra::Environment<
    infra::CheckTimeComponent<false>
    , infra::TrivialExitControlComponent
    , basic::TimeComponentEnhancedWithSpdLogging<basic::real_time_clock::ClockComponent, false>
>;
using M = infra::RealTimeApp<Env>;
using R = infra::AppRunner<M>;

// liftMulti：一个动作产出 std::vector<int>，下游 exporter 会逐条收到每个元素。
void runMultiOutput() {
    Env env;
    R r(&env);

    infra::DeclarativeGraph<R>("", {
        {"numbers", M::constFirstPushImporter<int>(5)}
        // 产出 {5, 50, 500} 三个结果
        , {"expand", M::liftMulti<int>([](int x) {
            return std::vector<int>{ x, x * 10, x * 100 };
        })}
        , {"print", [](M::InnerData<int> &&x) {
            std::ostringstream oss;
            oss << "收到元素：" << x.timedData.value;
            x.environment->log(infra::LogLevel::Info, oss.str());
        }}
        , {"numbers", "expand"}
        , {"expand", "print"}
    })(r);

    r.finalize();
    infra::terminationController(infra::TerminateAfterDuration { std::chrono::seconds(2) });
}

// dispatchTupleAction：把一个 tuple 输出拆成几路，分别接到不同类型下游。
void runTupleOutput() {
    Env env;
    R r(&env);

    infra::DeclarativeGraph<R>("", {
        {"importer", M::constFirstPushImporter<std::tuple<std::string, int>>({"abc", 10})}
        , {"split", M::dispatchTupleAction<std::string, int>()}
        , {"printStr", [](std::string &&s) {
            std::cerr << "字符串分支：" << s << std::endl;
        }}
        , {"printInt", [](int &&x) {
            std::cerr << "整数分支：" << x << std::endl;
        }}
        , {"importer", "split"}
        , {"split", 0, "printStr"}   // 第 0 路（string）
        , {"split", 1, "printInt"}   // 第 1 路（int）
    })(r);

    r.finalize();
    infra::terminationController(infra::TerminateAfterDuration { std::chrono::seconds(2) });
}

// 多输入：一个动作接收两个不同类型的输入，内部被建模成 std::variant<int,std::string>。
// 用 kleisli2（数字后缀 2 = 输入路数），再通过多次 execute 把两个 source 接到同一动作上。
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
        }
    );
    auto emptyExporter = M::simpleExporter<int>([](M::InnerData<int> &&) {});

    // 第一次 execute：把 intImporter 接到 handler 的第 0 路输入，得到 handler 的输出源头。
    auto out = r.execute("handler", handler, r.importItem("intImporter", intImporter));
    // 第二次 execute：把 strImporter 接到 handler 的第 1 路输入。
    r.execute(handler, r.importItem("strImporter", strImporter));
    // 把 handler 的（空）输出接到 emptyExporter，让图完整。
    r.exportItem("empty", emptyExporter, std::move(out));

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
