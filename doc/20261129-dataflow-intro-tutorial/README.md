# TM Kit 数据流图入门培训材料 + 配套示例

**任务开始时间：** 2026-11-29  
**任务结束时间：** 2026-11-29  
**状态：** 完成  
**分支：** `feature/dataflow-intro-tutorial`（commit `a672a00`）

## 背景

面向初级开发人员（可能非 C++ 背景）产出一套介绍 TM Kit 框架（聚焦 tm_infra 的**数据流图**）的培训材料，以及配套示例程序。

要求：浅显易懂、尽量少涉及具体代码实现、覆盖主要节点类型与图的连接方式；结构上先铺垫主流编程范式，再引出 tm_infra 的范式思想。

## 方案（含被放弃的方案和原因）

- 培训材料 = **单个 HTML 页**（`tutorial/index.html`），用 HTML 元素 + JS 库（three.js、highlight.js）做交互式、可视化呈现；交付方式 = 仓库文件 + 发布页（Artifact）。
- 可视化 = three.js 做 3D 交互图（可旋转/缩放、数据粒子沿边流动）作主视觉；核心概念用 2D SVG 动画讲清。
- 运行模式只讲 `RealTimeApp` 与 `TopDownSinglePassIterationApp`（`SinglePassIterationApp` 一句话带过）——用户明确要求。
- 配套示例 6 个（三类节点、on-order facility、连接方式、双模、多输入/多输出、Graphviz）。
- 培训材料形态从 Markdown 改为单 HTML 页——用户中途变更。

## 代码改动（按文件列出）

- 新增 `tutorial/index.html` —— 单 HTML 培训页（含 3D 图、交互式切换、6 示例指南）。
  - 后续修订（用户要求加详）：新增「第一个程序」章节（逐块讲 Environment/App 类型/AppRunner/节点与图，含 Environment 必须组件表）；节点类型章节列出 AbstractImporter / AbstractExporter / AbstractOnOrderFacility 及 facility 三捆绑的具体接口定义；图连接章节列出 AppRunner 连接接口表；运行模式章节详细讲实时（多线程 push）/ 回测（单线程时间队列 push）的执行模型与 importer/exporter 实现方法。
  - 后续修订（用户要求用底层接口）：示例与讲解全部改用底层接口——`M::uniformSimpleImporter` / `M::liftPure` / `M::simpleExporter` / `M::liftPureOnOrderFacility` 造节点，`registerXxx` + `execute` / `connect` / `placeOrderWithFacility` 组图；`DeclarativeGraph` / `GenericLift` 从教学中移除，仅在页面「图连接」一节作为「扩展（进阶再学）」提一句。ex3 由「命令式 vs 声明式」改为「连接与分支（source.clone）」。
  - 后续修订（用户要求）：编程范式只讲面向对象 / 函数式 / 数据流三种，做成点击标签切换的详细解释（各含一句话、核心思想、生活类比、在 TM Kit 里的角色）；Action 节点补充「可自定义继承 `M::AbstractAction<A,B>`（实现 handle、用 publish 产出，经 `M::fromAbstractAction` 接入）」，不再声称 action 只能靠 lift。
  - 后续修订（用户要求）：第一章标题改为「程序 = 数据结构 + 算法」，补两张卡讲 TM Kit 对应关系（数据结构 = 节点输入输出数据定义/交换协议，算法 = 节点处理逻辑）；3D 演示图的数据粒子按「类型」着色（原始数据/变换结果/订单/响应各一色）、按「时间」变化亮度与大小（越接近下游越亮越大），图例同步更新。
  - 后续修订（用户要求）：全文去除口语化表达与任务背景描述（如「这份培训面向…」「点选」「踩坑」「一条龙」「hello world」「怎么跑/怎么拼」「路 1/路 2」等），改用正式表述；步骤 eyebrow 改为主题词（概述/程序结构/节点/图连接/运行模式/示例）。
  - 后续修订（用户要求）：调整章节顺序——「编程范式」（程序 = 数据结构 + 算法 + 三种范式）提到最前，且范式讲解中不再引入 TM Kit 具体内容（去掉各范式面板的「在 TM Kit 里的角色」和「总结：TM Kit = …」）；原 hero「把程序看成一张数据流图」及 3D 图移到范式之后成为独立「数据流图」节，并把「程序 = 数据结构 + 算法 → TM Kit 对应」（数据结构=节点数据定义、算法=节点处理逻辑）两张卡放到该节；导航新增「数据流图」。
  - 后续修订（用户要求）：节点章节为四种节点各配一张 2D 示意图，直观展示其在图中的形态与进/出方向——importer（椭圆、只出不进）、exporter（矩形、只进不出）、action（圆角矩形、进+出）、on-order facility（六边形、订单 Key 流入/响应 KeyedData 流出 + 虚线环示意「允许成环」），节点形状/箭头颜色沿用语义色，箭头用 currentColor 适配深浅主题。
  - 后续修订（用户要求）：在图连接之后新增「综合示例（贯穿回顾）」章节——新建 `ex7_all_nodes` 示例（一个图依次用 importer→action→action→facility→exporter，造节点/register/execute/placeOrderWithFacility 全流程），页面配一张 5 节点 2D 流程图 + 节点类型/作用/数据进出的对照表 + 核心代码 + 回顾要点；导航、示例指南、README 同步更新为 7 个示例。
  - 后续修订（用户要求）：把 action 的几种 lift 拆开单独讲解、各配 2D 图——liftPure（实线出边，必产出 1 个）、liftMaybe（虚线出边，可能不产出）、liftMulti（一次扇出多条边，产出多个）、输出 std::variant（dispatchTupleAction，tuple→variant 按类型分到两分支）；kleisli / enhancedMaybe 作一句补充说明。
  - 后续修订（用户要求）：综合示例章节补两样——① 像 ex1 那样内联 ex7_all_nodes 的完整源码（`<details>` 折叠）；② 新增 ex7 专用 3D 数据流动画（第二个 three.js 场景 `graph3d-ex7`），5 节点一字排开，每条边上的数据粒子用 CanvasTexture 文字贴图显示真实数值（n → 2n → 订单 2n → 结果 (2n)²，示例值 0/1/2 与对应 0/2/4/16）。
  - 后续修订（用户要求）：两个 3D 场景默认不自动旋转（只保留拖动旋转/滚轮缩放）。
  - 后续修订（用户要求）：3D 节点改用更有趣的造型（用 three.js 图元拼装）——importer 用「寒冰射手」（绿头 + 冰蓝炮管 + 豌豆，朝下游 +X 射击）、action 用会绕 Y 轴转动的「齿轮」、facility 用「售货机」（投订单→出商品）、exporter 用「打印机」（出纸）；两个场景共用同一 `makeNode` 逻辑（各自内联），action 齿轮在 animate 里旋转。
  - 后续修订（用户纠错）：修正运行模式章节对 RealTimeApp 的错误描述——RealTimeApp 的 `PossiblyMultiThreaded=true` 只表示「允许并发」（节点加锁），框架本身不创建线程；是否多线程、数据如何产生完全取决于 importer 的 `start()` 实现（可线程循环 publish / 事件回调 / 同步推送后返回）。同步修正了对比表「线程」「数据怎么推」两行，以及「App 类型」卡片、ex1 代码注释、App 类型段里「实时多线程」的表述。
  - 后续修订（用户要求）：运行模式 RealTimeApp 部分补充「节点的执行器（executor）」小节（参考 tm_kit_reference `tm_infra/10-realtime-executors.md`）——ExecHandler 负责分派与时间/版本检查，executor 决定 handler 回调在哪执行；`SuggestThreaded(false/true)` 选 Inline / Threaded（默认 `DedicatedThreadExecutor`），附四种执行器对比表（Inline / DedicatedThread / SharedPool(strand) / Moodycamel）及「执行器只对 RealTimeApp 生效、回测忽略」的说明。
  - 后续修订（用户纠错+补充）：①「输出 std::variant」卡片不再用 `dispatchTupleAction` 举例（那是实现特定功能的接口），改为说明输出 variant 的接口仍是 `liftPure`/`liftMaybe`/`liftMulti`，只是 `f(A)` 的返回值是 `std::variant`（配图与代码同步更新）；② 新增「多输入：N 输入 lift」小节——多输入建模成 `std::variant`，对应带数字后缀的 lift（`liftPure2`/`liftMaybe2`/`kleisli2`，后缀=输入路数，最高 20），配两路输入汇入一张 2D 图、`liftPure2` + `std::visit` 代码示例，以及「多次 execute 把多个 source 接到同一 action」的连接方式。
  - 后续修订（用户要求）：图连接章节改用最底层的 `connect(source, sink)` + `actionAsSource`/`actionAsSink`/`importerAsSource`/`exporterAsSink` 讲解，`execute`/`importItem`/`exportItem` 作为便捷接口顺带介绍（接口表加「层次」列，补一段说明 `execute` = connect(source, actionAsSink) 后返回 actionAsSource）。同步更新「第一个程序」、综合示例章节的连边代码，以及 ex1/ex3/ex4/ex5/ex6/ex7 示例程序（改用 `connect` + `actionAsSource`/`actionAsSink`；ex5 multi_input 仍用 `execute` 接多输入 variant），全部重新编译运行验证通过。
  - 后续修订（用户要求）：图连接章节把「注册」和「连接」拆成两个独立小节——「第一步：注册节点（起名）」（registerImporter/registerAction/registerExporter/registerOnOrderFacility，强调只是登记、还没连边）与「第二步：连接（连边）」（connect + 句柄、execute 便捷、Source 只 move 一次、placeOrderWithFacility），接口表移到两小节之后作「接口速查」。
  - 后续修订（用户要求）：「第二步：连接」内部再按三步讲解——① `Source<T>`/`Sink<T>` 的句柄结构（记住类型 T、`clone()`、`registeredNodeName()`，Source 只能 move 一次）；② 节点如何转换成句柄（`importerAsSource`/`actionAsSource`/`actionAsSink`/`exporterAsSink`）；③ 用 `connect(source, sink)` 连成边（类型不匹配编译期报错）。
  - 后续修订（用户要求）：图连接章节补「④ 多输入/多输出节点的连接」——多输入（输入端 variant）用多次 `execute(action, source)` 逐路接；多输出（输出端 variant）用 `connect_N_I`（`connect_2_0`/`connect_2_1` 把 variant 源的第 0/1 路接到 typed sink）；输出 tuple 作单个值接、要拆用 `dispatchTupleAction`，liftMulti 同类型多输出无需特殊连接。
  - 后续修订（用户要求）：action 章节按「输入/输出形式」重组——标题改为「action 的 lift：按输入/输出形式区分」，先讲输入维度（单输入 A vs 多输入 variant + 数字后缀），再看输出形式四卡（liftPure 必产出 / liftMaybe 可能不产出 / liftMulti 输出多个 / liftPure 返回 variant）；原在节点章节末尾的「多输入：N 输入 lift」整段移入 action 章节（4 张输出卡之后），末尾「多进多出怎么建模」表保留作速查。
  - 后续修订（用户要求）：把四种输出形式的展示方式统一成与「多输入」一致的整块风格——原 2 列卡片网格改为逐块的「h4 标题 + 段落说明 + 带 figcaption 的 figure + codeblock 代码」，四块（liftPure/liftMaybe/liftMulti/输出 variant）与「多输入：N 输入 lift」视觉一致。
  - 后续修订（用户要求）：调整页面元素样式使结构更清晰——h2 标题加 accent 下划线（::after 短横条）标记章节、h3 子标题用 accent 色区分、代码块加 accent 左边条、表格表头加 accent 底色、章节上下间距加大（2.2→2.6rem）。
  - 后续修订（用户要求）：把 `r.connect(r.importerAsSource(x), r.actionAsSink(y))` 这类内联写法改成「先转成 Source/Sink 句柄存变量、再单独 connect」两步（HTML 四处讲解代码 + ex1/ex3/ex4/ex5/ex6/ex7 示例程序全部同步），全部重新编译运行验证通过。
  - 后续修订（用户要求）：综合示例 ex7 改为包含不同输入/输出形式的 action——主流水线 numbers(importer)→expand(liftMulti 多输出)→onlyEven(liftMaybe 可能不产出)→makeKey(liftPure 单入单出)→square(facility)→print(exporter)，另加多输入/多输出分支 tags(importer) 与 numbers 汇入 merge(liftPure2 多输入) 再经 classify(输出 variant) 分流到 printInt/printStr；同步更新页面 2D 图（双行分支图）、节点表、简明代码、完整源码、回顾要点与 ex7 专用 3D 动图（6 节点主流水线 + 真实数值 n→{n,n+10}→偶数→订单→平方）。ex7 重新编译运行验证通过。
  - 后续修订（用户要求）：ex7 专用 3D 图同时显示两条分支——扩展为 11 节点（主流水线 6 + 分支 tags/merge/classify/printInt/printStr 5）、10 条边（主流水线 5 + 分支 5），分支放下行、主流水线放上行，相机 lookAt 居中到 y=-0.4、dist 增到 18；3D 提示同步说明上下两行。
- 新增 `tutorial/README.md` —— 培训材料定位 + 示例构建/运行说明。
- 新增 `tutorial/meson.build` —— subdir 串起 6 个示例子目录。
- 新增 `tutorial/ex1_hello_pipeline/` —— importer→action→exporter 最小流水线。
- 新增 `tutorial/ex2_on_order_facility/` —— 按单设施（liftPureOnOrderFacility + Key/KeyedData）。
- 新增 `tutorial/ex3_connection_styles/` —— 命令式 vs 声明式两种连接写法。
- 新增 `tutorial/ex4_two_modes/` —— 同一份模板化图，实时 / 回测双模。
- 新增 `tutorial/ex5_multi_io/` —— 多输出（liftMulti / dispatchTupleAction）+ 多输入（kleisli2 + variant）。
- 新增 `tutorial/ex6_graphviz/` —— writeGraphVizDescription 输出 DOT。
- 修改根 `meson.build` —— 加 `subdir('tutorial')`。
- 修改根 `README.md` —— 加 tutorial 指引。

## 测试与验证

构建（release，gcc-toolset-15，`source build-common/build-env-setting.sh`）：

```bash
ninja -C builddir_release -j4 \
  tutorial/ex1_hello_pipeline/ex1_hello_pipeline \
  tutorial/ex2_on_order_facility/ex2_on_order_facility \
  tutorial/ex3_connection_styles/ex3_connection_styles \
  tutorial/ex4_two_modes/ex4_two_modes \
  tutorial/ex5_multi_io/ex5_multi_io \
  tutorial/ex6_graphviz/ex6_graphviz
```

6 个目标全部编译链接通过。运行结果：

| 示例 | 命令 | 结果 |
|---|---|---|
| ex1 | `./tutorial/ex1_hello_pipeline/ex1_hello_pipeline` | 打印 0,2,4,6,8…（翻倍）✓ |
| ex2 | `./tutorial/ex2_on_order_facility/ex2_on_order_facility` | 订单 0→0、1→1、2→4、3→9…（平方）✓ |
| ex3 | `… declarative` / `… imperative` | 均输出 84（42×2）✓ |
| ex4 | `… top_down` | 6 条 2020-01-01 历史时间戳，跑完自然结束 ✓ |
| ex4 | `… real_time` | 按挂钟时间每 1s 一条，6s 后结束 ✓ |
| ex5 | `… multi_output / tuple_output / multi_input` | 分别输出 5,50,500 / abc,10 / 整数+字符串 ✓ |
| ex6 | `./tutorial/ex6_graphviz/ex6_graphviz` | 生成 ex6_graph.dot，节点/边描述正确 ✓ |

## 兼容性与注意事项

- 全部改动在 tm_examples 仓库，tm_infra/tm_basic/tm_transport 无改动。
- 术语译名遵循 `tm_kit_reference/GLOSSARY.md`（on-order facility = 按单设施）。
- 示例用最小 Env（`CheckTimeComponent<false>` + `TrivialExitControlComponent` + `TimeComponentEnhancedWithSpdLogging<real_time_clock::ClockComponent, false>`），无网络组件；ex2 加 `IntIDComponent<uint32_t>` 提供 Key 生成。
- 实时示例用 `terminationController(TerminateAfterDuration{…})` 保证确定性退出；回测示例靠 `FlagExitControlComponent` + final 标记自然结束。
- 培训页的 Artifact 发布被环境阻止（当前会话走 `ANTHROPIC_AUTH_TOKEN`，需 claude.ai 登录），仓库文件不受影响、可本地打开。

## 相关文档

- 框架概念参考：`tm_kit_reference/tm_infra/00-overview.md`、`05-app-runner.md`、`QUICK_START.md`
- 后续（push 后）：同步 `tm_kit_reference`（QUICK_START 后挂入门教程链接、登记术语、重跑 `tools/gen_agent_index.py`）
