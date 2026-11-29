# TM Kit 数据流图入门教程

面向初级开发人员（可能非 C++ 背景）的培训材料 + 配套示例，聚焦 tm_infra 的**数据流图**。

## 培训材料

用浏览器打开 [index.html](index.html)（单 HTML 页，含 three.js 3D 图、2D SVG 动画、交互式切换）。内容结构：

1. 编程范式铺垫（数据流 + 函数式）
2. 图 = 节点 + 边（三类核心节点）
3. 节点细节（多进多出、on-order facility 按单设施）
4. 图连接方式（命令式 vs 声明式）
5. 运行模式（实时 RealTimeApp vs 回测 TopDownSinglePassIterationApp）
6. 6 个配套示例指南

页面引用了 cdnjs 的 three.js / highlight.js（需联网加载）。

## 配套示例

6 个单文件示例，每个对应教程的一节。示例都用**底层接口**（`M::liftPure` / `M::uniformSimpleImporter` / `M::simpleExporter` / `registerXxx` / `execute` / `connect` / `placeOrderWithFacility`）写就，不用 `DeclarativeGraph` / `GenericLift` 这些便捷接口（它们作为进阶内容在页面里另提）：

| 目录 | 演示内容 |
|---|---|
| `ex1_hello_pipeline` | 最小流水线：importer → action → exporter（造节点/注册/连边三步） |
| `ex2_on_order_facility` | 按单设施：带标签的"下单 → 响应"（liftPureOnOrderFacility + placeOrderWithFacility） |
| `ex3_connection_styles` | 连接与分支：一个 source 接多个下游（source.clone） |
| `ex4_two_modes` | 同一份图，实时 / 回测两种模式 |
| `ex5_multi_io` | 多输入（variant）/ 多输出（tuple / vector） |
| `ex6_graphviz` | 用 Graphviz 输出 DOT 图 |

### 构建

在 tm_examples 仓库下（已按 `build-common/build-env-setting.sh` 配好环境、启用 gcc-toolset-15 后）：

```bash
# 只编译 tutorial 相关目标（ninja 会自动重新生成 meson 配置）
ninja -C builddir_release -j4 \
  tutorial/ex1_hello_pipeline/ex1_hello_pipeline \
  tutorial/ex2_on_order_facility/ex2_on_order_facility \
  tutorial/ex3_connection_styles/ex3_connection_styles \
  tutorial/ex4_two_modes/ex4_two_modes \
  tutorial/ex5_multi_io/ex5_multi_io \
  tutorial/ex6_graphviz/ex6_graphviz
```

### 运行

```bash
cd builddir_release

./tutorial/ex1_hello_pipeline/ex1_hello_pipeline                       # 跑 3 秒，观察 0,2,4,6,8…
./tutorial/ex2_on_order_facility/ex2_on_order_facility                 # 观察订单→平方结果
./tutorial/ex3_connection_styles/ex3_connection_styles                    # 分支：×2=84、×3=126
./tutorial/ex4_two_modes/ex4_two_modes top_down                        # 回测：6 条历史时间戳
./tutorial/ex4_two_modes/ex4_two_modes real_time                       # 实时：按挂钟时间
./tutorial/ex5_multi_io/ex5_multi_io multi_output                      # 或 tuple_output / multi_input
./tutorial/ex6_graphviz/ex6_graphviz                                   # 生成 ex6_graph.dot
```
