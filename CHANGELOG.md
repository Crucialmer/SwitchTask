# 更新日志 (CHANGELOG)

本文档记录 **SwitchTask** 的所有版本迭代与维护更新内容。

---

## [v4.6.2] - 2027-01-02

优化单行布局下的 **`E` / `D`** 方向操作体验：单行时不再触发上下键循环，专注左右选择。

### ✨ 交互优化

- **单行忽略 `E` / `D` 纵向导航**：在「缩略图卡片」与「胶囊卡片」模式仅有一行时，按 **`E` / `D`**（及非搜索模式下的 **`↑` / `↓`**）不再退化为左右循环，仅由 **`S` / `F` / `←` / `→` / `Tab`** 控制左右切换；
- **搜索模式兼容**：搜索模式下由于左右方向键用于移动输入框光标，单行搜索结果仍保留 **`↑` / `↓`** 浏览；
- **经典图标网格防误触**：在 `KeyboardHooker` 中保留 `E` / `D` 原始键码，避免单行「经典图标网格」下误触发预览/最小化滚轮动作。

---

## [v4.6.1] - 2027-01-02

新增左手单手盲操 **`ESDF`** 方向导航键，与方向键及 Vim `HJKL` 并存零冲突。

### ✨ 交互升级

- **`ESDF` 上下左右选择**：切换器非搜索模式下支持 **`E`（↑）/ `D`（↓）/ `S`（←）/ `F`（→）** 移动选中卡片，配合 **`Alt+Tab` 呼出 → `ESDF` 选卡 → `Space` 确认**实现左手单手闭环操作；
- **完整隔离零冲突**：`Ctrl+F` 依旧打开 Spotlight 搜索；进入搜索模式后 `E / D / S / F` 自动完全放行，不影响正常打字输入；方向键与 `H J K L` 完整保留。

---

## [v4.6] - 2027-01-01

缩略图卡片网格美学升级：**分辨率自适应固定每行上限 + 末行水平居中**，不拆分前排、彻底守住空间记忆与中轴对称。

### ✨ 布局与交互升级

- **分辨率自适应单行上限**（`CoreLogic::preferredThumbMaxCols`）：
  - 窄竖屏（`< 800px`）：每行 **2** 个；标准竖屏（`800~1099px`）：每行 **3** 个；
  - 笔记本 / 主流 1080p / 4K@200%（`1100~2299px`）：每行 **4** 个（`1~4` 窗单行舒展，`5~8` 窗前排纹丝不动）；
  - 2K@100% / 4K@150%（`2300~3199px`）：每行 **5** 个；
  - 21:9 带鱼屏 / 4K@100%+（`≥ 3200px`）：每行 **6** 个；
  - 超多窗口（17~50+）自动放宽列数，继续保住完全无滚动。
- **末行自动水平居中（`CenteredGridListWidget`）**：超过第一行上限后不再拆散第一行，新卡片自动在末行中轴对称居中排布；DWM 实时画面、浮空毛玻璃角标、滑动选中透镜与鼠标命中区全链路像素级严格对齐。
- **最近 X 垂直方向键导航**：`↑ / ↓` 在末行居中卡片与上一行之间自动按视觉中心横坐标就近跳转，手感自然连贯。

### 🧪 回归测试

- 更新并扩充 `tests/test_core_logic.cpp` 中 `testThumbCardMetrics()`，覆盖全分辨率单行上限、`4→5` 窗尺寸零抖动、末行居中坐标与最近 X 垂直导航。

---

## [v4.5] - 2027-01-01

全量自检收口品质打磨版：消除缩略图卡片切焦多余 DWM IPC、完善状态同步、统一快捷键语义、补齐多屏任务栏与设置/文档细节。

### ⚡ 性能与稳定性

- **缩略图卡片键盘导航零 DWM IPC**：`currentItemChanged` 在 `LayoutThumbCards` 模式下仅更新滑动透镜与角标选中边框（`setSelectedHwnd`），不再触发全量 `syncCardThumbnails()`，多窗口快速连按丝滑零卡顿；
- **状态同步完善**：右下角 `[−]` 切换最小化同步更新 `allWindows`（退出搜索不回退状态）；中键/`Ctrl+W`/外部销毁关闭窗口后实时重算同软件组 `isGroupStart`，组首品牌色竖标始终高亮准确；
- **统一 `Ctrl+Alt+Tab` 开关语义**：呼出状态下再按 `Ctrl+Alt+Tab` 与 `Alt+Tab` 一致，直接关闭切换器。

### 🖥️ 多屏、交互与文档

- **多显示器任务栏顺序全扫描**：后台 UIA 刷新同时扫描主屏 `Shell_TrayWnd` 与副屏 `Shell_SecondaryTrayWnd` 并去重，副屏独占应用也能精准对齐任务栏顺序；
- **设置界面层级优化**：`SettingsDialog` 中将「切换器布局模式」置顶，并明确标注预览呈现方式（舞台集成 / 悬浮卡片）适用范围；
- **底栏按钮悬停提示**：`[🔍]`、`[−]`、`[×]` 圆形玻璃微按钮补齐原生 `QToolTip` 提示；
- **文档同步**：全面更新 `README.md` 与配置参考至 `v4.5` 默认缩略图卡片、任务栏空间记忆、浮空毛玻璃角标、`Alt+Tab` 开关与 `Win+D` 缓存预览等现行特性。

---

## [v4.4.1] - 2027-01-01

精简缩略图卡片顶栏视觉，统一采用**左下角浮空毛玻璃应用角标**作为单一软件身份锚点。

### ✨ 美学与排版优化

- **去除顶栏重复小图标**：`IconOnlyDelegate` 缩略图卡片顶栏统一为 `[3px 品牌色竖标] + [14/13/12px 粗体标题] + [状态点] + [1–9 键帽]`，消除上下重复图标并多出约 `24px` 标题显示空间；
- **浮空角标全档位一直保留**：`Widget::syncCardThumbnails()` 与 `CardBadgeOverlay` 扩展支持三档等比缩放——大卡 **`36px`**、中卡 **`30px`**、密集卡 **`22px`**，始终停靠在缩略图左下角；无 DWM 画面或关闭缩略图时仍回退居中高清大图标。

---

## [v4.4] - 2027-01-01

交互开关、默认布局与缩略图卡片软件图标全方位打磨。

### ✨ 更新内容

- **`Alt+Tab` 呼出/关闭切换开关**：默认驻留模式（`SwitchPinned`）下，切换器已呼出时**再次按下 `Alt+Tab` 直接关闭切换器**（内置 `s_altTabDown` 自动重复守卫，按住不放绝不闪开闪关；面板内单纯按 `Tab`、方向键、滚轮仍正常循环选择；经典 `release_alt` 模式维持原行为）；
- **默认布局升级为「缩略图卡片」**：`ConfigManager`、`Widget`、`IconOnlyDelegate` 默认布局统一改为 `LayoutThumbCards`（`cards`），设置界面标注 **`缩略图卡片 (推荐)`**；
- **修复浮空应用图标角标不可见 + 恢复顶栏高清图标**：
  - 修复 `CardBadgeOverlay::syncOver()` 直接调用 Win32 `SWP_SHOWWINDOW` 绕过 Qt `show()` 导致 `isVisible()` 恒为 `false`、`paintEvent()` 从未执行的根因，左下角浮空毛玻璃应用大图标（大卡 `36px` 底座 / 中卡 `30px` 底座）现已正常悬浮在实时缩略图上；
  - 缩略图卡片顶栏始终呈现高清软件图标（位于品牌色锚点竖条右侧），无论窗口尺寸、是否最小化或缩略图首帧加载中，每张卡片都具备平衡完整的软件身份识别。

---

## [v4.3.3] - 2027-01-01

优化**缩略图卡片 (`LayoutThumbCards`)** 模式下的鼠标悬停交互：选中渲染层完全归键盘控制，不再被鼠标悬停抢占或叠加悬停色层。

### ✨ 交互优化

- **悬停不抢占键盘焦点与选中框**：`Widget::eventFilter` 在 `LayoutThumbCards` 模式下禁用 `MouseMove` 悬停实时选中，确保蓝色高亮框、浮空角标高亮与底部标题始终锁定在键盘控制位置；
- **去除卡片悬停外观变化**：`IconOnlyDelegate` 在 `LayoutThumbCards` 模式下移除非选中卡片的悬停底色/亮边变化；
- **直点交互完整保留**：鼠标左键单击任意缩略图卡片仍可直接切换进入对应窗口，中键关闭窗口保持不变；经典图标网格与胶囊卡片模式维持原有悬停行为。

---

## [v4.3.2] - 2027-01-01

修复按下 **`Win+D`** 或最小化窗口后，缩略图卡片隐藏窗口画面内容的问题。

### 🐛 修复内容

- **按 DWM 实际缓存决定预览显示**：`Widget::syncCardThumbnails()` 移除对 `info.isMinimized` 的一刀切隐藏，改为先调用 `DwmQueryThumbnailSourceSize()` 探测显存缓存画面——`Win+D` 及常规最小化窗口只要存在有效帧（`> 48×48`），继续照常显示窗口内容（柔和透明度 `235/255` 区分最小化状态）与左下角浮空毛玻璃应用角标；
- **兜底与顶栏图标精准同步**：`IconOnlyDelegate` 新增 `m_noThumbHwnds` 状态，仅在关闭缩略图、DWM 注册失败或窗口从未渲染过（无有效缓存帧）时回退显示居中高清应用图标与顶栏小图标，彻底避免兜底图标透在有效预览画面后方。

---

## [v4.3.1] - 2027-01-01

修复缩略图卡片中**同一软件多个打开文件的顺序与任务栏缩略图顺序不一致**的问题。

### 🐛 修复内容

- **实时监听窗口打开事件（`EVENT_OBJECT_SHOW`）**：在 [winEventHook.cpp](src/utils/winEventHook.cpp) 增挂 `EVENT_OBJECT_SHOW`（并配合 `EVENT_SYSTEM_FOREGROUND` 补漏），软件运行期间新开的每个文件窗口毫秒级按真实打开顺序登记，与任务栏缩略图顺序实时一致；
- **冷启动精准还原创建先后**：修复首次入库直接沿用 `EnumWindows` 逆向 Z-order 导致的反序问题；新增 `Util::getWindowCreationTimestamp()` 优先按 **UI 线程创建时间（`GetThreadTimes`）/ 进程创建时间（`GetProcessTimes`）** 升序补录，同线程或未知时间戳时按 `EnumWindows` 逆序（深层优先）近似还原；
- **任务栏“从不合并”模式精准匹配**：`CoreLogic::matchTaskbarRank()` 在同 `Appid` 存在多个独立任务栏按钮时按标题细分精确 `rank`，`sortIndicesTaskbarOrder()` 组内优先按 `taskbarRank` 升序排列。

### 🧪 回归测试

- `tests/test_core_logic.cpp` 新增“从不合并”同软件多按钮按标题细分匹配与组内 `taskbarRank` 排序断言。

---

## [v4.3] - 2027-01-01

新增 **任务栏顺序空间记忆** 与 **浮空毛玻璃应用角标 + 品牌主色识别（A+B 组合）**，让缩略图卡片位置始终熟悉可预期、不同软件一眼秒认。

### 🧭 新增：任务栏固定顺序 + 同软件聚拢（`WindowOrder`）

- **空间记忆零洗牌**：后台线程通过 Windows **UI Automation (`IUIAutomation`)** 异步节流读取 `Shell_TrayWnd` 按钮坐标，按任务栏从左到右顺序排列窗口并自动将同软件窗口聚拢（组内按首次出现顺序固定），呼出 `Alt+Tab` 时零阻塞、卡片绝不来回跳动；
- **智能光标落位**：卡片位置绝对固定，但呼出时蓝色选中框自动跳到“上一个活跃窗口”所在卡片，继续保留一键秒切回上一窗口的顺畅手感；
- **四级身份匹配**：`AUMID` → 完整路径（兼容 `{GUID}\...`）→ 可执行文件名 → 任务栏按钮标题兜底，未匹配应用按首次出现序稳定排在末尾；
- **设置项可控**：设置中心「交互与免打扰」卡片新增「窗口排序方式」三选一：**`卡片按任务栏 (推荐)` / `全部任务栏序` / `最近使用`**（对应 `config.ini` `WindowOrder = auto / taskbar / mru`）。

### 🎨 新增：浮空毛玻璃应用角标 + 品牌主色氛围（方案 A + B）

- **浮空应用大图标角标（`CardBadgeOverlay`）**：采用单层透明鼠标穿透覆盖窗口叠加在 DWM GPU 实时缩略图之上，每张缩略图左下角渲染带柔和双层投影与品牌光晕的毛玻璃应用大图标（大卡 `40px` 底座 / 中卡 `32px` 底座，超密集小卡自动隐藏）；
- **顶栏品牌主色微光与分组锚点**：自动从应用图标提取 HSV 主品牌色（LRU 缓存），在卡片顶栏铺设克制横向渐变微光，并在左缘绘制圆角品牌色竖条（同软件组首卡与选中卡高亮），相邻同软件卡片自然成块；
- **标题空间最大化**：启用浮空角标时自动省略顶栏重复小图标，让 `14px / 13px` 粗体窗口标题拥有更宽展示空间。

### 🧪 回归测试

- `tests/test_core_logic.cpp` 新增 `testTaskbarOrderSort()`，覆盖任务栏 `Appid` 规范化、中英文窗口数后缀剥离、4 级匹配、固定顺序聚合排序与初始焦点智能落位。

---

## [v4.2.2] - 2027-01-01

放大**实时缩略图卡片 (`LayoutThumbCards`)** 顶栏标题字号与视觉比例，采用三档响应式尺寸自适应，日常窗口数下与底部 `ui->label` (`14px` Bold) 完全对齐。

### ✨ 视觉与排版优化

- **三档响应式卡片顶栏**：`computeThumbCardMetrics` 与 `IconOnlyDelegate` 同步升级为三档布局：
  - **大卡（常规，`w >= 260 && h >= 190`）**：顶栏 `36px` / 标题 **`14px` Bold** / 图标 `18px` / 键帽 `18px`；
  - **中卡（中等，`w >= 180 && h >= 125`）**：顶栏 `32px` / 标题 **`13px` Bold** / 图标 `16px` / 键帽 `16px`；
  - **密集卡（超多窗口或小屏）**：顶栏 `26px` / 标题 **`12px` Bold** / 图标 `14px` / 键帽 `15px`；
- **缩略图内井像素自动对齐**：`Widget::syncCardThumbnails` 继续基于 `thumbCardHeaderH` 计算 DWM 实时画面区域，无需额外偏移补偿；
- **回归测试增强**：`tests/test_core_logic.cpp` 新增 `headerH` 三档范围与大卡/50 窗口档位断言。

---

## [v4.2.1] - 2027-01-01

统一卡片模式窗口标题字重为原生 **`QFont::Bold` (700)**，提升 Windows DWM 毛玻璃背景下的清晰度并与底部标题栏 / 托盘菜单保持一致。

### ✨ 视觉与排版优化

- **胶囊卡片与缩略图卡片全量加粗**：`LayoutPillCards` 与 `LayoutThumbCards` 的窗口标题均切换为原生 `QFont::Bold`，消除 `Microsoft YaHei UI` 在毛玻璃上 `Normal (400)` 笔画偏细发虚的问题；
- **选中态层次微调**：未选中卡片标题调整为更柔和的 `80%` 亮度（深色 `rgba(230,236,246,204)` / 浅色 `rgba(32,36,44,204)`），配合选中态 Liquid Glass 透镜与纯白/深 slate 标题及蓝色指示条，主次关系依旧一目了然；
- **搜索高亮对比增强**：`drawHighlightedText` 在命中搜索词时自动将非匹配字符回落至 `QFont::Normal` 并降低不透明度至 `72%`，确保即使在全粗体标题基线下，命中关键词依然鲜明突出。

---

## [v4.2] - 2027-01-01

全面淘汰视觉失衡的左右分栏紧凑列表，重构为 **macOS 26 (Tahoe / Liquid Glass) 三态中轴对称卡片架构**：`经典图标网格` / `胶囊卡片` / `缩略图卡片`。

### 💎 新增：胶囊卡片视图（`SwitcherLayout = pills`）

- **中轴绝对对称**：上方保留与经典图标网格像素级一致的 **`50%` 屏高 × `1.78`** 巨幕实时预览舞台，下方将单行纯图标升级为整齐对称的微玻璃胶囊标题卡（应用图标 + 窗口标题 + `1–9` 键帽 + 状态微点）；
- **零滚动自适应**：按窗口数量与屏高自动切换 `44px → 36px → 30px` 三档密度与多列平衡排版（多行自动让渡舞台至 `38% / 28%`），兼顾标题直读与巨幕清晰度；
- **平滑兼容迁移**：旧版配置 `SwitcherLayout = list` 自动无缝迁移为 `pills`。

### 🖼️ 新增：实时缩略图卡片矩阵（`SwitcherLayout = cards`）

- **macOS 26 同心圆角实时卡片**：遵循 Tahoe 同心曲率规范（外面板 `R=24` → 卡片 `R=12` → 内凹缩略图井 `R=7`），每张卡片顶部集成 `16px` 图标 + 标题（字重高亮）+ `1–9` 键帽，主体内嵌独立 **DWM GPU 硬件加速实时画面**（画面与标题一览无余，零盲切）；
- **微软 DWM 最佳实践生命周期**：多路缩略图按需动态注册、切换/过滤/隐藏时立即 `DwmUnregisterThumbnail` 彻底释放；最小化窗口自动切换居中高清图标兜底，跨桌面窗口呈现克制半透提示；
- **最优面积矩阵求解**：全自动最大化单卡可视面积，支持 1~50+ 窗口零滚动排布与 `↑/↓/←/→` 二维键盘导航。

### ⚙️ 设置与文档

- 设置中心「切换器布局模式」升级为三选一：**`经典图标网格` / `胶囊卡片` / `缩略图卡片`**；
- `CoreLogic.h` 与 `tests/test_core_logic.cpp` 替换为 `computePillCardMetrics` 与 `computeThumbCardMetrics` 全量零滚动回归测试。

---

## [v4.1.4] - 2027-01-01

将紧凑列表模式的右侧预览舞台尺寸与经典图标网格**严格统一**，两种布局切换时预览大小零落差。

### 🖼️ 统一 `50%` 屏高百分比基准

- **与经典图标网格完全对齐**（`CoreLogic::computeCompactListMetrics`）：
  - 宽屏左右分栏下右侧舞台高度统一按**屏幕可用高度的 `50%`** 计算、宽度按 `1.78 (16:9)` 推导（多列让渡底线 `38%`），与经典网格像素级一致：
    - 1080p（`1920×1032`）：**`918 × 516`**
    - 2K（`2560×1392`）：**`1239 × 696`**
    - 21:9 带鱼屏（`3440×1392`）：**`1239 × 696`**（按高度驱动，绝不拉伸过宽）
    - 8K（`7680×4200`）：**`3738 × 2100`**
  - 单元测试同步校验紧凑列表与经典网格的像素级一致尺寸，并保持全场景零滚动不越界。

---

## [v4.1.3] - 2027-01-01

大幅放大紧凑列表模式的右侧 DWM 实时预览舞台，达到影院级清晰度。

### 🖼️ 影院级大画幅预览舞台优化

- **移除 `860px` 硬上限并提升分栏占比**（`CoreLogic::computeCompactListMetrics`）：
  - 宽屏左右分栏下预览舞台目标宽度从屏幕的 `42%`（封顶 `860px`）提升至 **`58%`（无硬上限）**，高度上限提升至屏幕可用高度的 **`64%`**（按 `1.72` 宽高比协调舒展）；
  - 1080p 屏预览面积较 `v4.1.2` 提升约 **2 倍**（`806×453 → 1114×648`），2K 屏提升约 **3 倍**（`860×483 → 1485×863`），4K / 8K 巨屏同步按比例释放全部画幅空间；
  - 窄屏/竖屏上下堆叠模式预览高度上限同步从 `33%` 提升至 `40%`。
- **收窄舞台内缩留白**（`Widget::updateStageThumbnailProperties`）：内边距由 `10px` 精简至 `6px`，缩略图更贴合圆角内凹舞台井，画面更饱满锐利。

---

## [v4.1.2] - 2027-01-01

按 **macOS 26 Spotlight / Raycast** 视觉标准重构紧凑列表选中态与字体对比度，彻底解决亮蓝底叠加白字发白发糊的问题。

### 🎨 美学与可读性精修（方案 A）

- **紧凑列表专属「通透冷蓝液态玻璃」选中条**（`Theme.h` / `Widget`）：
  - 经典图标网格完整保留高亮马卡龙婴儿蓝；
  - 紧凑列表选中态改用低亮度冷蓝玻璃渐变（深色 `rgba(132,198,255,0.26) → rgba(88,162,255,0.16)`，浅色 `rgba(0,122,255,0.15) → rgba(0,122,255,0.09)`）配合发光亮蓝 `3px` 左侧锚点竖条。
- **超 WCAG AAA 级文字对比度（`> 10 : 1`）与原生真字重阶梯**（`IconOnlyDelegate`）：
  - 深色选中主标题采用纯白 `#FFFFFF`、副标题冷银白 `rgba(220,234,252,0.73)`、搜索命中 `#7CC8FF`；浅色选中主标题深墨黑 `#0F172A`、副标题 `#344258`、搜索命中 `#005EC4`；
  - 规避 `Microsoft YaHei UI` 在 `500/600` 的字重断层，选中态启用原生 **`Bold (700)`**，未选中态使用 **`Normal (400)`**；黄金字号阶梯升级至 `14/11px`（44px）、`13/10px`（36px）、`13/11px`（28px），数字键帽同步收敛主次层次。

---

## [v4.1.1] - 2027-01-01

紧急修复 `v4.1` 紧凑列表视图的字体污染与布局显示异常问题。

### 🐛 Bug 修复

- **修复前 9 行字体污染与中文基线/裁切问题（`IconOnlyDelegate`）**：
  - 此前绘制数字键帽时修改了 `painter->font()`（`Cascadia Mono / Consolas`），导致前 9 行标题、副标题与胶囊错误继承等宽字体并在中文处回落宋体；现改为从 `option.font` 构建独立的基准 UI 字体（`Segoe UI Variable Text` + `Microsoft YaHei UI`），等宽字体仅局部用于键帽；
  - 文本绘制统一启用 `Qt::TextSingleLine` 并清洗换行符，双行标题/副标题高度放宽至 `20px + 16px` 消除 100%–150% DPI 下缘切边。
- **修复左栏显示错位、窄条与末行折列消失问题（`Widget` / `IconOnlyDelegate`）**：
  - 重写 `IconOnlyDelegate::sizeHint()` 显式返回精确行宽高，杜绝依赖 Qt 默认尺寸推算；
  - `applyLayoutModeToListWidget()` 仅在模式真正变化时调用 `setViewMode()`，避免反复重置 `gridSize` 产生无效 `QSize(-1, 44)`，并在紧凑列表下关闭 `uniformItemSizes` 脏缓存；
  - 单列（`cols == 1`）与多列（`cols > 1`）彻底分离：单列禁用 `wrapping` 与 `gridSize` 走原生稳态竖向列表，多列与高度均预留 `+2px` 分数 DPI 容差；
  - `relayoutGeometry()` 与 `showEvent()` 在更新选中聚光透镜前同步调用 `lw->doItemsLayout()`，并在视口 `Resize` 事件后实时重对齐透镜。

---

## [v4.1] - 2027-01-01

将「紧凑列表视图」全面升级为 **100% 零滚动自适应多列布局**，并融合 **Raycast / Alfred / Contexts** 标志性生产力与美学精修。

### 📐 零滚动自适应多列紧凑列表（`CoreLogic::computeCompactListMetrics`）

- **彻底告别滚动条与翻页**：自动按窗口数量与可用屏幕区无级切换布局密度——单列 `44px` 舒展双行（1080p 可放 ~18 个）→ 单列 `36px` 紧凑双行（~23 个）→ 单列 `28px` 极简单行（~30 个）→ 超出单列上限时自动平衡拓展为多列（50–90+ 窗口一屏完整总览，支持 `←`/`→` 跨列直跳与滚轮切行）。
- **宽屏分栏秩序感精修**：左右分栏下搜索框精准收束对齐至左列列表正上方（与右侧预览舞台顶齐平），两栏之间新增 `1px` 上下渐隐毛玻璃竖线分隔器；右侧舞台随左列拉伸时自动保持合理宽高比垂直居中。

### ⚡ 键盘直达与搜索反馈升级

- **前 9 行等宽数字键帽与一键瞬切**：前 9 个窗口右侧显示 `Cascadia Mono / Consolas` 微型键帽（筛选后动态重排为 `1`–`9`）；非搜索态按 `1`–`9`（含小键盘）、搜索态按 `Alt+1`–`9` 一步直达切换；新增 `Home` / `End` 首尾跳转。
- **搜索命中词元单色字重高亮（`CoreLogic::findMatchSpans`）**：标题、应用名与单行内联副标题对命中词元采用 Bold + 品牌蓝高亮（无刺眼黄底），未命中文字略降不透明度，一眼看清匹配依据。

### ✨ 视觉细节与保留完整标题核对

- **保留底部全宽居中完整标题（`ui->label`）**：方便在左栏标题因列宽截断时二次核对完整路径/标题（支持中段智能省略）；左下角 `[🔍]` 旁新增轻量计数胶囊（`N` 或筛选态 `M/N`），自动避让绝不遮挡。
- **选中态 `3px` Apple 蓝微锚点与三级对比度阶梯**：聚光透镜左侧增加垂直微光竖条，拉升浅色玻璃模式下的焦点辨识度。

---

## [v4.0] - 2027-01-01

聚焦真实多窗口生产力体验与 100% 公共 Win32/COM/Qt6 稳定 API，新增 **Spotlight 即时搜索**、**紧凑列表视图**、**Windows 11 虚拟桌面感知** 与 **高精度圆角裁切与入场微动效**。

### 🔍 Spotlight 风格即时搜索（Type-to-Filter）

- **零冲突唤起**：弹窗可见时按 `/`、`Ctrl+F` 或点击面板左下角对称圆形玻璃微按钮 `[🔍]` 即可打开顶部胶囊搜索框（与右下角 `[−]`/`[×]` 形成视觉平衡）；关闭搜索时 Vim `H/J/K/L` 快捷键完全无冲突。
- **钩子级搜索协作（`KeyboardHooker::s_searchActive`）**：搜索模式下自动放行字符、退格、左右光标、空格与中文输入法/剪贴板快捷键直达输入框，仅保留 `Tab`/`↑`/`↓` 导航、`Enter` 切换、`Ctrl+W` 关窗与 `Esc` 逐级退出（首按清空搜索并恢复完整列表，再按关闭切换器）。
- **毫秒级多词过滤**：新增纯逻辑 `CoreLogic::matchesWindowFilter`，支持跨窗口标题 / 可执行文件名 / 应用名的多词不区分大小写实时筛选（基于弹窗快照零 Win32 重复枚举），无匹配时展示优雅空状态提示。

### 📋 紧凑列表视图模式（`SwitcherLayout`）

- **双布局自由切换**：受 `alt-tab-macos` 启发，在设置中心新增「经典图标网格 / 紧凑列表视图」选项（`SwitcherLayout = grid / list`，默认 `grid`）。
- **横竖屏自适应分栏**：宽屏（`≥ 900px`）开启舞台集成时自动采用左侧紧凑列表（`28×28` 图标 + 标题 + 应用副标题 + 状态胶囊）与右侧 DWM 实时预览分栏；窄屏/竖屏自动回退上下堆叠，滚动时保持滑动聚光透镜精准贴合裁剪视口，并保留原生纵向滚轮滚动。

### 🖥️ Windows 11 虚拟桌面（Spaces）感知（`VirtualDesktopScope`）

- **跨桌面窗口可选枚举**：基于公开标准 COM 接口 `IVirtualDesktopManager`（`CLSID_VirtualDesktopManager`，栈局部生命周期零关闭竞态）与 `DWM_CLOAKED_SHELL` 过滤，支持在设置中心切换「仅当前桌面 / 显示所有桌面」（`VirtualDesktopScope = current / all`，默认 `current`），自动剔除挂起 UWP 与幽灵壳窗口。
- **跨桌面视觉徽标与顺滑跳转**：跨桌面窗口在网格视图右下角呈现 Apple 蓝指示点、在底栏与列表行尾显示「跨桌面」液态玻璃胶囊；切换时自动调用 `SwitchToThisWindow(hwnd, TRUE)` 配合 `SetForegroundWindow` 触发 Windows Shell 桌面过渡。

### ✨ 玻璃圆角精修、入场微动效与 CTest 扩展

- **高精度三次贝塞尔 HRGN 采样**：`applyWindowContinuousRegion` 改为每角 24 段直接采样 Apple continuous corner 贝塞尔曲线（严格对齐 `e=1.20r, k=0.32e`），消除 100%–400% DPI 下的折线棱角。
- **轻盈入场淡入**：弹窗首次显现时叠加 `70ms OutCubic` 微淡入过渡（严格遵循系统「动画效果 / Reduce Motion」无障碍开关）。
- **纯逻辑单元测试扩展**：`CoreLogic.h` 新增 `extractExeBaseName`、`matchesWindowFilter`、`computeCompactListMetrics` 并在 `tests/test_core_logic.cpp` 中补齐完整回归用例（覆盖空串、中文 Unicode、多词跨字段、1080p 分栏、窄屏堆叠、8K 与搜索空结果守卫）。

---

## [v3.9] - 2027-01-01

对标 **macOS 26.2 (Tahoe / Liquid Glass)** 最新设计规范与生产力交互体验，补齐双切窗模式、全屏免打扰与 CTest 纯逻辑回归测试。

### 🎨 macOS 26.2 Liquid Glass 材质与动效精修

- **新增「通透 Clear / 轻雾 Tinted」玻璃通透度选项（`GlassStyle`）**：在设置中心支持实时切换高透折光（Clear）与高对比轻雾（Tinted），同时作用于主切换器面板、悬浮预览卡片与托盘右键菜单。
- **外圈暗色分离细线（Outer Dark Hairline）**：为 `Theme::paintLiquidGlassSurface` 补齐 macOS 原生外暗内亮双层边缘描边，彻底解决深色玻璃叠在纯白网页上边缘发白糊开的问题。
- **动态镜面流光 + 弹簧物理透镜**：聚光透镜升级为 `125ms OutBack` 轻弹阻尼滑动曲线，并在玻璃表面叠加随当前焦点平滑移动的低饱和径向微光。
- **遵循系统「动画效果（Reduce Motion）」无障碍开关**：自动探测 Windows `SPI_GETCLIENTAREAANIMATION`，关闭系统动画时将滑动透镜、舞台悬停微光、悬浮预览卡片、开关/分段控件与气泡通知切换为即时反馈。
- **中英混排光学字体栈升级**：Windows 11 下西文/数字优先采用 `Segoe UI Variable Display / Text`，汉字自动回落 `Microsoft YaHei UI`，整体排版更接近 SF Pro + 苹方。

### ⚡ 交互体验与免打扰升级

- **双切窗手感模式（`SwitchBehavior`）**：默认保持「松开保持驻留 (`pinned`)」，新增「松开立即切换 (`release_alt`)」可选开关；无论哪种模式，`Ctrl+Alt+Tab` 始终固定驻留。
- **全屏独占应用免打扰与排除进程列表**：默认启用 `SHQueryUserNotificationState` (`QUNS_RUNNING_D3D_FULL_SCREEN`) 自动放行全屏游戏 `Alt+Tab` / `Alt+`` `；同时支持在 `config.ini` 中配置 `ExcludedProcesses`（逗号/分号分隔进程名，空列表零锁零开销短路）。
- **面板右下角圆形玻璃微操作按钮**：新增 `[−]`（最小化/还原）与 `[×]`（关闭）圆形微按钮（位于 DWM 缩略图合成层外、与底部标题垂直居中对齐且绝不重叠），悬停分别泛 Apple 琥珀暖光与红光。

### 🧪 工程化与 CI 回归测试

- **抽取纯逻辑核心 `CoreLogic.h` 并接入 CTest**：将任务栏窗口数解析、版本号归一化、更新包文件名安全校验、排除进程解析与自适应网格数学（含 1080×1920 竖屏与 8K 超清屏）纳入 `SwitchTaskTests`，在 GitHub Actions Release 工作流每次构建后自动运行 `ctest`。

---

## [v3.8] - 2026-12-03

深度稳定性加固与 **macOS 26 (Tahoe / Liquid Glass)** 设计美学及微交互全面精修。

### 🛡️ 稳定性加固与缺陷修复

- **修复任务栏滚轮切换数值解析回归（TaskbarWheelHooker）**：修复 `QStringView::toInt()` 无法解析 `"1 个运行窗口"` 等带后缀文本导致恒返回 `0` 的缺陷，改为零堆分配前导数字扫描，彻底恢复任务栏滚轮切换。
- **修复竖屏 / 窄屏下舞台布局 `qBound` 崩溃与宽度溢出（Widget）**：在 `recomputeAdaptiveGrid()` 与 `relayoutGeometry()` 中根据可用工作区宽度钳制舞台高度与最小宽度，并严格对齐最长标题宽度计算，消除竖屏越界断言风险。
- **修复低级钩子启动竞态与快速连按 `Alt+Tab+Tab` 吃键问题**：
  - `KeyboardHooker` 与 `TaskbarWheelHooker` 改用 `std::shared_ptr<std::promise<bool>>` 与原子实例句柄，消除超时后栈内存悬垂引用与跨线程读取竞态；
  - 新增 250ms 入队窗口期判断，连按 `Alt+Tab+Tab` 直接经 Qt 事件队列顺延切换而非重置列表；
  - 放开弹窗可见但非前台（如开始菜单或管理员窗口持有焦点）时的 `Esc` / `Tab` / 方向键控制，并避免空闲态每次松开 `Alt` 唤醒 GUI 线程。
- **修复 `AttachThreadInput` 挂起窗口防卡死与僵尸置顶窗死角**：调用 `AttachThreadInput` 前检查 `IsHungAppWindow()`；焦点切至同进程其他窗口或光标移出未持有焦点的面板时自动收起。
- **修复任务栏滚轮多余 `MOUSEEVENTF_LEFTUP`、UWP 包版本比较与退出生命周期**：
  - 严格配对 `taskbarLeftHeld` 按压释放状态，校验延时切换句柄有效性并移除重入风险高的 `processEvents()`；
  - 修复 `AppUtil::comparePackageFullNames()` 误用 `SUCCEEDED()` 判断 Win32 错误码的问题，补齐后台预热线程 `aboutToQuit` 等待与 `Startup::off()` 无闪窗 `CreateProcessW` 清理；
  - 主入口 `winSwitcher` 改由 `std::unique_ptr` 托管确保退出时正常析构释放 DWM 资源；`UpdateDialog` 关闭中止下载、状态枚举化并增加批处理文件名字符白名单保护。

### 🎨 macOS 26 (Liquid Glass) 美学与交互精修

- **连续超椭圆精准毛玻璃裁切与透明开关闭环（setWindowBlur）**：新增 `applyWindowContinuousRegion` 基于物理 DPI 连续曲率路径生成 `HRGN` 裁切窗口模糊区，彻底消除 `r=24/18/16/12` 大圆角四角模糊“耳角漏底”；系统关闭「透明效果」时显式切换至 `ACCENT_DISABLED`。
- **95ms `OutCubic` 平滑滑动聚光透镜与最小化状态标识**：
  - 选中聚光透镜由 `Widget` 底层统一渲染，支持 `95ms OutCubic` 跨格平滑滑移；
  - 为已最小化窗口增加克制的图标透明度区分与底部 `4px` 状态微点，并在大舞台右上角叠加「已最小化」液态玻璃胶囊角标。
- **DWM 缩略图边界与精度精修**：通过 `DWMWA_EXTENDED_FRAME_BOUNDS` 裁切 Win32 隐形缩放阴影边，修正高 DPI 下 `QRect::right/bottom` 1px 偏移，`ThumbnailPopupWidget` 先注册缩略图再计算尺寸并增加 `16ms` 悬停合帧与目标矩形去重，向下翻转避让底部标题栏。
- **跨窗口质感与组件对齐**：
  - `SettingsDialog`、`UpdateDialog` 与 `MacToast` 统一由 `Theme::paintLiquidGlassSurface` 绘制连续超椭圆外框（移除 QSS 圆形圆角冲突），`MacToast` 取消固定高度支持长文案自适应撑高；
  - `MacTitleBar` 补齐失焦中性灰态与不可缩放窗口禁用绿灯（`UpdateDialog` 标题栏全宽贴边）；`MacSegmentedControl` / `MacToggleSwitch` 支持键盘焦点与 12px 清晰字体；
  - 托盘菜单新增浅色选中态白色箭头资源 `chevron-right-selected.svg`、混合 DPI 动态图标刷新及真实钩子/更新呼吸状态灯联动。

---

## [v3.7] - 2026-11-26

新增「弹出任务窗口颜色」独立配色选项（默认深色），并将「界面外观主题」精确收敛为仅作用于系统托盘右键弹出窗口。

### 🎨 主题架构解耦与视觉体验优化

- **新增「弹出任务窗口颜色」独立选项（默认深色 `dark`）**：
  - 在设置中心（`SettingsDialog`）新增专属「弹出任务窗口颜色」配置卡片（配以 macOS 风格紫色对比圆徽标与全胶囊分段选择器），支持在 **`深色 (推荐)` / `浅色` / `跟随系统`** 三档之间自由切换，实时生效无需重启。
  - 独立配置键 `SwitcherThemeMode = dark / light / auto`（默认 `dark`），统一驱动 Alt+Tab 主切换面板（`Widget`）、选中透镜与悬浮实时预览卡片（`ThumbnailPopupWidget`）。
- **「界面外观主题」精确收敛为仅作用于托盘右键弹出窗口**：
  - 将 `ThemeMode` 的作用域严格限定在系统托盘右键菜单及其子菜单（`Theme::isMenuDark()`），不再干扰弹出任务窗口，也不再覆写 Qt 全局 `colorScheme`。
  - 设置窗口、检查更新窗口与悬浮通知气泡自然跟随 Windows 系统深浅色模式，确保与系统环境和谐统一，同时避免篡改系统级主题探测导致「跟随系统」失效。
  - 优化 `SettingsDialog::adjustDialogGeometry()` 小屏夹取边界保护，确保极小屏幕或高 DPI 缩放下无越界断言风险。

---

## [v3.6] - 2026-11-25

全面对标 **macOS 26 (Tahoe / Liquid Glass)** 设计美学与全链路代码深度审计优化。

### 🎨 macOS 26 (Liquid Glass) 设计美学升级

- **真正的 Liquid Glass 多层光学材质与深浅色自适应（Adaptive Liquid Glass）**：
  - 统一抽象 `Theme::paintLiquidGlassSurface` / `paintLiquidGlassStageWell` / `paintLiquidGlassWindowRim` 光学渲染原语，为主切换面板、悬浮预览卡片、设置/更新窗口与气泡通知赋予一致的 macOS 26 玻璃质感。
  - **主切换器与悬浮预览全面支持浅色 / 深色自适应**：彻底修复此前切换器面板与舞台井硬编码暗色、忽略系统/配置深浅色主题的缺口；深色呈深邃黑曜液态玻璃，浅色呈晶莹冰雾液态玻璃。
  - **双轴对角镜面折光斜边（Prismatic Bevel）+ 顶部内切受光弧**：精准还原 macOS 26 Liquid Glass 左上受光、侧翼柔化、右下漫反光的真实玻璃边缘光学层次。
  - **Apple 连续曲率超椭圆圆角与严格同心度（Concentricity）**：新增 `Util::continuousRoundedRectPath`（等效 `CALayerCornerCurve.continuous` 贝塞尔连续曲率），主面板升级至 `r=24px` 连续大圆角配 `r=14px` 舞台内井，悬浮卡片采用 `r=18px` 配 `r=10px` 光学井（`18 - 8 = 10` 精确同心）。
  - **Windows 辅助功能「透明效果」自动降级回退（Reduce Transparency HIG）**：自动读取 `EnableTransparency` 系统设置，用户关闭系统透明效果时自动切换至高对比度实体表面。
- **macOS 26 Liquid Glass 聚光选中透镜（IconOnlyDelegate）**：
  - 将原本平涂色块选中底升级为垂直渐变玻璃透镜 + 顶部内高光弧 + 纤细折射外轮廓（保留经典马卡龙·婴儿蓝基因），悬停态同步升级为轻磨砂玻璃透镜与细边缘光。
- **丝滑微交互与原生控件精修**：
  - **舞台与悬浮卡片 140ms `OutCubic` 平滑悬停微光动效**：取代生硬的二值跳变，光标掠过视窗时边框柔亮并浮现品牌光晕。
  - **三灯联动交通灯（MacTitleBar）**：还原原生 macOS 交通灯组悬停机制——光标移至红/黄/绿任意一灯时，三灯同步显露极细符号。
  - **全胶囊分段选择器与液态开关（MacControls）**：`MacSegmentedControl` 升级为 macOS 26 全胶囊底轨与浮空玻璃滑块，修复原先未开启 `setMouseTracking` 与 `m_hoverIndex` 死代码导致的悬停无反馈缺陷，并修复连点动画回跳；`MacToggleSwitch` 新增悬停提亮与按压微拉伸光泽动效；`MacCategoryBadge` 升级为连续超椭圆高光图标。
  - **气泡通知上浮入场（MacToast）与全胶囊按钮**：通知气泡新增 12px 上浮滑入 + 淡入协同动画并消除首帧闪现与重复关闭竞态；对话框按钮与徽标全面升级为 macOS 26 胶囊圆角，托盘菜单升级至 `12px` 圆角与 `6px` 胶囊选中项。

### 🚀 架构审计、缺陷修复与全链路性能优化

- **彻底根治 UAC / 锁屏 / 安全桌面后修饰键卡死劫持 `Tab` 的隐患（KeyboardHooker）**：
  - 以内核权威标志 `LLKHF_ALTDOWN` 为准实时校准 Alt 状态，并对 Ctrl/Shift/Win 引入零常规开销的懒自愈复核，彻底杜绝安全桌面吞掉 `WM_KEYUP` 后修饰键永久粘滞的问题；钩子线程 ID 升级为 `std::atomic<DWORD>`。
- **修复无锁双击屏蔽跨线程数据竞争（ClickShield Memory Ordering）**：
  - 将 `Util::ClickShield` 从 `memory_order_relaxed` 升级为 `acquire/release` + 原子代际计数器（`generation`），`pendingRelease` 归属钩子线程独占，严格符合 C++20 内存模型。
- **修复多行折行 38% 舞台让渡失效与关窗后网格不回弹（Widget Layout）**：
  - 抽取统一的 `recomputeAdaptiveGrid`，修复此前多行模式下从已缩小的 `cell` 继续递减导致 12% 让渡空间未被回收的逻辑漏洞；在关窗（中键 / `Ctrl+W` / `EVENT_OBJECT_DESTROY`）重排时同步重新求解网格，多行可自动回落单行、压缩格自动恢复 `80px`，并同步更新悬浮预览卡片位置。
- **渲染热路径零配置 I/O 与路径缓存命中率跃升**：
  - `ConfigManager` 引入衍生状态缓存并在 `set()`/`sync()` 时即时失效并广播 `configEdited()`，设置面板修改主题/缩略图模式立即全应用生效，同时彻底消除 `paintEvent` 逐帧读取 `QSettings` 的开销。
  - `Util::squirclePath` 升级为按 `(width, height, exponent)` 归一化原点缓存 + 平移复用，跨图标绘制命中率由 ~10% 跃升至 99.9%。
  - `Widget::mouseMoveEvent` 引入 `stageHovered` 状态去重，彻底消除光标移动期间每像素触发的冗余重绘。
  - 消除首次呼出切换器时 `prepareListWidget()` 与 `forceShow()` 重复触发 `updateThumbnailForCurrentItem()` 与悬浮窗提前闪烁的问题。
- **资源生命周期与后台安全加固**：
  - 消除 `Widget::setupLabelFont` 的静态 `this` 捕获 lambda、`rotateTaskbarWindowInGroup` 的无父级静态 `QTimer` 泄漏，以及 `SystemTray::showUpdateDialog` 退出时未释放对话框的隐患。
  - `Startup::off()` 的旧计划任务清理迁移至后台线程异步执行，切换开关动画彻底零卡顿。
  - `AppUtil::StartAppCache` 升级为泄漏式堆单例，消除应用极速退出时后台异步预热线程与静态析构竞态。
  - `UpdateChecker` 补齐 10 秒请求超时与 GitHub 重定向主机白名单校验；`UpdateDialog` 进度条修复 `qint64 -> int` 窄化风险；主面板失焦判定兼容悬浮卡片区域防误收起。

---

## [v3.5] - 2026-11-21

点击大画幅窗口预览直接切入程序、鼠标中键视窗快速关闭与 macOS 级交互微光反馈。

### 🎨 界面与交互美学

- **大画幅视窗与悬浮卡片直接点击直达（Direct Preview Interaction）**：
  - 彻底打通“所见即所得”操作链路：鼠标左键单击中央大画幅预览窗口（`stageRect`）任意区域，立即激活并置顶当前程序，切换器平滑收起。
  - 悬浮微型卡片模式（`ThumbnailPopupWidget`）同步支持点击预览卡片直接切入目标窗口。
  - 底部居中任务标题栏（`ui->label`）同步支持点击直接切换。
- **鼠标中键窗口快速关闭（Middle-Click Window Close）**：
  - 鼠标中键单击大画幅窗口画面或悬浮卡片，即可直接向该程序发送 `WM_CLOSE` 优雅关闭请求（支持应用自身的保存确认弹窗）。
  - 支持保持切换器显示状态下连续关闭多个窗口，关闭后自动平滑重排居中，全部关完自动收起。
- **macOS 风格手型光标与高亮微光交互（Hover Sheen & Pointing Cursor）**：
  - 鼠标移动至大窗口画面上方时，光标自动切换为手型光标（`PointingHandCursor`）。
  - 舞台外发光圆角轮廓在鼠标悬停时产生细腻的动态柔和提亮效果（微光透明度由 `26` 提升至 `52`），提供即时、优雅的“可点击”视觉确认。
- **全局防穿透点击盾保护（Anti-Click-Through Shield）**：
  - 点击窗口切换瞬间自动武装 `Util::armClickShield`，吞掉切换器隐藏瞬间的鼠标释放与连击抖动，彻底杜绝点击穿透误触到切入后的程序内容。

---

## [v3.4] - 2026-11-13

macOS 风格 50% 影院级大画幅舞台与最大 8K 超高分辨率屏幕无损自适应适配。

### 🎨 界面与交互美学

- **50% 影院级大画幅舞台（Cinema Stage Scaling）**：
  - 舞台高度全面升级为随当前屏幕可用高度的 **50%** 动态响应式计算（在 1080p 下达 `516px`，16:9 画幅展开至 `889 × 500px`），缩略图实际显示面积较 v3.2 **暴增 258%（翻 3.6 倍）**。
  - 彻底跨越“识别色块轮廓”时代，代码行结构、IDE 报错信息、浏览器网页正文、聊天窗口最近消息等**无须真正切换激活窗口，在切换器内即可直接一眼扫清**。
  - 舞台背景内凹圆角升级为 `16px` 连续超椭圆微发光深色井，与面板外轮廓（18px）浑然一体。
- **全链路无损适配至最大 8K 超高清屏幕（Full 8K Retina Adaptation）**：
  - 彻底清除所有硬编码像素天花板，在 1080p、2K、4K 直至 **8K（$7680 \times 4320$）** 等各类显示器及混合 DPI 缩放下，舞台始终保持严格等比的 50% 巨幕呈现。
  - 任务标题安全容纳上限由固定像素扩展为随当前屏幕宽度自适应分配 **60%**（在 8K 下可达 4600px+），杜绝长标题与复杂文件路径被强制截断。
  - 悬浮微型卡片（`ThumbnailPopupWidget`）按屏幕可用尺寸比例动态伸缩（最大规格自动延伸至 $600\text{px} \sim 2400\text{px}$ 范围）。
- **多行折行自适应让渡机制（Multi-Row Smart Yielding）**：
  - 在窗口较少单行排布时，全量释放 50% 巨幕视野；
  - 当后台打开大量窗口（20+）触发多行折行时，舞台高度智能微调退让至可用高度的 **38%**，将垂直空间优先让渡给应用列表，确保切换器底部与任务栏始终保持通透的呼吸感。

---

## [v3.3] - 2026-11-08

macOS 风格黄金视觉重心定位优化，解决大画幅面板底部偏重下坠问题。

### 🎨 界面与交互美学

- **macOS 黄金视觉重心居中定位**：
  - 废弃原先基于整屏粗暴居中（`geometry().center()`）的方式，改以**剔除任务栏后的实际可用桌面工作区（`availableGeometry().center()`）**作为基准锚点，彻底消除任务栏高度带来的不对称挤压。
  - 引入基于人机工程学视知觉的**向上微偏浮动（上浮可用高度的 4.5%）**，在 1080p 下上移约 46px、2K 屏约 62px、4K 屏约 95px（全分辨率自适应）。
  - 顶部与底部留白比例达到优雅的 1 : 1.25 黄金分割，大画幅缩略图刚好落在平视自然焦距线，界面悬浮感更轻盈、视野更舒适。

---

## [v3.2] - 2026-11-08

全链路性能与输入架构最优化、macOS 26 现代化美学缩略图升级与 8K 超高分辨率完美适配。

### 🚀 架构与性能优化

- **输入钩子专属独立线程（Low-Level Hooks Dedicated Threads）**：
  - 将全局低级键鼠钩子（`WH_KEYBOARD_LL` 与 `WH_MOUSE_LL`）从 Qt GUI 主线程剥离，迁移至独立的最高优先级 Win32 专属工作线程（`THREAD_PRIORITY_HIGHEST`），运行原生独立消息循环。
  - 彻底杜绝主线程进行高负荷 D3D 渲染或缩略图绘制时阻塞键鼠输入的问题，从根本上消除了系统 `LowLevelHooksTimeout` 强制掉钩（静默注销钩子）隐患。
- **修饰键零系统调用状态机（Zero-Syscall Modifier Tracking）**：
  - 彻底废除按键钩子回调中频繁触发内核态切换的 `GetAsyncKeyState`。
  - 改用 `KBDLLHOOKSTRUCT` 硬件原生标志位（`LLKHF_ALTDOWN`）与线程本地状态机跟踪 Alt/Ctrl/Shift/Win 按键状态，响应速度由毫秒级内核上下文切换降至亚微秒级纯位运算。
- **视图节点 Diff 原地复用与呼出零堆分配（Hot Path In-Place Reuse）**：
  - 废除每次呼出切换器时对 `QListWidget` 调用 `clear()` 全量销毁重建的开销，改为智能 Diff 增量比对并原地复用条目。
  - 窗口合法性过滤前置窗口标题长度与样式位掩码短路，结合静态栈缓冲与 `QStringView`，实现切换器呼出热路径上的零堆内存分配。
- **增量窗口销毁管理（WinEventHook EVENT_OBJECT_DESTROY）**：
  - 扩展系统级窗口事件监听，实时捕获窗口销毁事件并即刻从缓存与活动列表中剔除失效句柄；固定（pinned）状态下即时就地移除对应条目。
- **冷启动异步预热与系统解耦**：
  - 开始菜单快捷方式与 AUMID 映射由主线程迁移至后台 `QThreadPool` 线程池异步构建，彻底消除应用启动白屏与卡顿。
  - 彻底移除对 WinRT `PackageManager` 的跨进程 RPC 调用依赖，替换为 Windows 原生 C API `GetPackagePathByFullName`，并从工程中解绑 `windowsapp` 库。
  - 子视口渲染唤醒（`nudgeWindowRendering`）增加 32 层遍历深度上限，精准定向 Chromium / D3D 视口，防止复杂 Win32/IDE 应用界面假死。
  - 拆解 `Theme.h` 与 `SystemTray.h` Header-Only 巨型头文件，缩短构建时间。

### 🎨 视觉与美学升级

- **macOS 26 现代化大画幅缩略图**：
  - 舞台集成模式（`ThumbnailIntegrated`）高度由 190px 大幅扩充至 **280px**，实际画幅宽度上限提升至 **720px**，16:9 缩略图实际显示面积**暴增 130%（翻倍以上）**。
  - 网页标签页布局、文档标题、代码行结构与分栏一瞥即清，彻底告别“小邮票”式局促感。
  - 采用 macOS 现代化连续大曲率内凹圆角（14px）与顶端 1px 内切漫反射微光线，毛玻璃悬浮层次更加深邃立体。
- **悬浮卡片模式联动升级**：
  - 悬浮微型卡片（`ThumbnailPopupWidget`）最大尺寸同步由 340x210 升级至 **460x280**。
- **8K 超高分辨率与高 DPI 完美适配**：
  - 依托 Windows 原生 `Per-Monitor V2` 感知与 Qt6 浮点 DPI 穿透策略，全矢量路径与 DirectWrite 字体渲染在 4K/8K 屏幕上纯净清晰。
  - 原生提取 Windows Shell 256x256 巨型母图标（`SHIL_JUMBO`），在 8K @ 400% 缩放下实现物理点对点 1:1 绝对清晰呈现。

---

## [v3.1] - 2026-11-07

低风险缺陷修复与布局可达性，不引入新 UI。

### 修复

- **键盘钩子补前台门禁**：Tab / ` / Esc / 方向键不再在“弹窗可见但未取得前台”时劫持其他程序的按键（此前只有 Enter/Space/hjkl/W 有该判定）。
- **长路径窗口不再消失**：进程路径改用 `QueryFullProcessImageNameW` + 动态缓冲，去掉 `MAX_PATH` 截断与 PsApi 依赖。
- **进程路径解析加缓存**：新增 `HWND → (pid, path)` 的 thread_local 缓存（pid 校验句柄复用，上限 512 条），每次弹窗不再逐窗口 `OpenProcess`。
- **删除空转的选中动画**：delegate 从未读取 `selectionGrow`，动画却每帧强制整视口重绘；连同成员、setter 与两处调用一并移除。
- **呼出重试短路**：WinEvent 兜底路径在 60ms 内会连调 4 次，已显示时只 `forceShow()`，不再重复枚举/重建/重注册缩略图。
- **Release 关闭 qDebug**：定义 `QT_NO_DEBUG_OUTPUT`（`qInfo` / `qWarning` 保留），消除逐窗口日志开销。
- **删除 60ms 递归 `WM_NULL` 心跳**：它不改变 Chromium 的遮挡判定，只在面板可见期间持续向目标窗口及其数百个子窗口发消息。

### 改进

- **窗口过多时换行显示**：先压缩单元格（80 → 32px），仍放不下则换行；面板宽度按每行条目数、高度按行数计算，并补上垂直方向贴边夹取。原实现压到 48px 后直接夹取宽度，超出条目被裁掉且无滚动条，等于不可达（1366 屏 + 30 窗口即可触发）。

### 可观测性

- **可选耗时探针**：`SWITCHTASK_TIMING=1` 时经 `qInfo` 输出枚举 / 图标 / 布局 / 选中 / 呼出前台 / DWM 注册耗时。本机实测呼出路径 1~9ms，据此取消了原计划的“枚举与图标线程化”改造。

### 本版尝试后回退

- **「被遮挡」提示胶囊**：Chromium 的音频会话按进程划分（同一浏览器的窗口共享一个会话），公开 API 没有窗口级粒度，无法区分“当前窗口在放视频”还是“同进程另一个窗口在放”，误报不可避免。已移除，缩略图保持自然状态；实现保留在 `899b2fa` / `9bb598f`，若将来出现窗口级媒体检测方案可取回。

### 验证

- CI（Qt 6.8 + MSVC，/W4）编译通过。
- 本机实机验证：23 个窗口两行布局全部可达、关闭多余窗口后回到单行；Tab 在当前持有前台时正常循环；「可见但非前台」状态下 Tab / Esc 不再被吞；Alt+Tab 呼出 1~9ms。

---
## [v3.0] - 2026-11-07

### 🚀 SwitchTask v3.0 — 窗口选择与呼出彻底解耦规范化 & 全链路极速性能架构最优化 (Selection Decoupling & Architecture Optimization)

**SwitchTask** 正式发布重磅里程碑 **v3.0** 版本！本次更新深入聚焦用户操作体验与代码最优化：
1. **彻底解耦条目选中预览与桌面窗口呼出**：严格遵循“选中/浏览条目时仅在 SwitchTask 内部缩略图中实时变化，确认选择后目标窗口才弹起并激活”的标准切换器行为范式，彻底消除先前选中过程导致桌面真实窗口被强行跳出置顶的副作用；
2. **全链路架构级最优化审查**：精简窗口管理与 Z 序逻辑，移除无谓的跨进程状态变更与潜在层级竞争，确保纯净、轻量、高响应与极速体验；
3. **分发规范**：维持标准极简便携包 `SwitchTask.zip` 与 `SwitchTask.zip.sha256`。

#### 🌟 v3.0 核心更新与优化项
1. **选中预览与窗口呼出彻底解耦**：
   - **问题根治**：彻底移除切换浏览过程中的目标窗口 Z 序变动逻辑。无论通过键盘（Alt+Tab、方向键、数字键等）还是鼠标悬停移动浏览应用，桌面真实窗口均完全保持其既有的 Z 序层级与原始位置，不产生任何桌面跳跃、窗口前置或界面遮挡；
   - **纯净的 DWM 内存级映射**：所有预览画面均经由 Desktop Window Manager 在 SwitchTask 自身界面内无损投射，仅在 SwitchTask 内部更新舞台或悬浮缩略图；
   - **精准确认呼出**：仅在用户显式确认切换（松开 Alt 键、按 Enter/Space 键或鼠标左键单击条目）时，触发 `Util::switchToWindow` 唤醒并平滑前置目标窗口，完全符合顶级操作系统的切换器交互直觉。

2. **全链路代码最优化与精简**：
   - 彻底清理多余的 Z 序追踪变量与回滚分支，消除潜在的多窗口层级锁竞争与状态悬挂；
   - 优化 DWM 缩略图注册生命周期与心跳机制，确保低 CPU / GPU 占用，动画切换如丝般顺滑。

3. **标准便携分发**：
   - 统一提供标准安装包 `SwitchTask.zip` 及 `SwitchTask.zip.sha256`。

---

## [v2.9] - 2026-11-07

### 🚀 SwitchTask v2.9 — 全屏应用下网页视频缩略图黑框破局与 Z 序穿透唤醒 (Fullscreen Occlusion Penetration & Real-Time Video Preview Fix)

**SwitchTask** 正式发布 **v2.9** 版本！本版本专门彻底攻克：**在全屏应用（全屏游戏、全屏播放器、浏览器 F11 等）中呼出 SwitchTask 切换到视频网页时，窗口缩略图中视频播放部分出现黑色方框、无实时视频画面的顽疾**。

#### 🌟 v2.9 核心修复与优化项
1. **全屏遮挡与 Chromium OCCLUDED 状态深度破局 (`applyPeekingZOrder`)**：
   - **根本成因透析**：当用户身处全屏应用中时，该全屏窗口（通常具备 `WS_EX_TOPMOST` 或覆盖整块屏幕）在 Windows Z 序中将后台浏览器（如 Chrome / Edge）100% 遮盖。Chromium 的原生遮挡检测器 `NativeWindowOcclusionTrackerWin` 评估发现可视区域为 0，自动将网页置于 `OCCLUDED` 节电休眠态，其内核 `WebMediaPlayerImpl` 随即暂停向 DirectComposition 交换链提交视频解码帧。DWM 捕获时，DOM 原生黑色底板漏出，导致缩略图视频区域呈现为一个死黑方框且无画面；
   - **动态 Z 序安全穿透与置顶透视**：SwitchTask 引入全新的临时透视 Z 序管线（`applyPeekingZOrder`）。在切换选中目标窗口瞬间，利用 `SWP_NOACTIVATE`（零焦点抢占、不改变当前输入焦点）将其临时置顶至仅次于 SwitchTask 的 Z 序位置，瞬间打破全屏应用的物理遮挡，使 Chromium 立即侦测到 `VISIBLE` 可见态，光速唤醒 `WebMediaPlayerImpl` 与硬件视频交换链，使视频在缩略图中以 60fps 实时流畅播放，黑框彻底消散；
   - **零污染回滚机制 (`restorePeekingZOrder`)**：切换离开、按 Esc 取消或关闭 SwitchTask 时，自动将临时提升的窗口安全退回原本的非 Topmost 与相对 Z 序，确保全屏应用或原有桌面层级 100% 原样恢复；若用户最终敲击 Enter / 释放 Alt 确认切换，则平滑交接给常规激活管线。

2. **D3D/渲染视口子窗口深度脉冲唤醒**：
   - 升级 `Util::nudgeWindowRendering` 管线，利用 `EnumChildWindows` 同步遍历唤醒 Chromium 内部的 DirectComposition/D3D 子窗口（如 `Intermediate D3D Window`），确保后台 GPU/viz 消息循环瞬时响应；
   - 在舞台模式与悬浮模式中新增 50ms 与 120ms 两级微脉冲同步，保障从遮挡解除到首帧解码的无缝衔接。

3. **标准便携分发**：
   - 维持全集成极简发布规范，统一提供开箱即用的标准包 `SwitchTask.zip` 及 `SwitchTask.zip.sha256`。

---

## [v2.8] - 2026-11-07

### 🚀 SwitchTask v2.8 — Win11 Chrome YouTube 视频预览彻底修复与设置面板美学高度自适应 (Win11 Chrome YouTube DirectComposition Fix & Settings Aesthetic Auto-Height)

**SwitchTask** 正式发布 **v2.8** 版本！本次更新深入聚焦两大核心优化：
1. **彻底攻克 Windows 11 下 Chrome / Chromium 浏览器播放 YouTube 视频时在任务切换缩略图中视频区域出现白块/无画面、未能实时播放的问题**；
2. **重构设置面板（SettingsDialog）美学体验与动态自适应高度，完全消除滚轮滚动，所有设置卡片一眼舒展呈现**。

#### 🌟 v2.8 核心修复与优化项
1. **彻底攻关 Win11 Chrome YouTube 视频 DirectComposition 画面白屏问题**：
   - **Qt 级别常驻 `Qt::Tool` 窗口标志，阻止样式被擦除**：在 Qt 6 下，仅在 Win32 HWND 上手动调用 `SetWindowLongPtr` 设置 `WS_EX_TOOLWINDOW` 会在 `QWidget::show()` 时被 Qt 底层平台插件 `QWindowsWindow::updateWindowFlags()` 依据 Qt 自带 flags 完全覆盖冲刷。v2.8 在 Qt 级别显式声明 `setWindowFlag(Qt::Tool)`，使 `WS_EX_TOOLWINDOW` 在所有显示、重绘与状态变更中终身常驻，确保 Chromium 内核的 `NativeWindowOcclusionTrackerWin` 始终将其判定为穿透型免遮挡工具视窗，永不停滞、永不卸载后台 YouTube 硬件加速 DirectComposition 交换链；
   - **DWM 缩略图源矩形精准映射 (`DWM_TNP_RECTSOURCE`)**：Windows 11 DWM 在更新缩略图属性时，若未显式指定 `DWM_TNP_RECTSOURCE`，DWM 合成器默认采用回退启发式算法，极易将 DirectComposition 子视表面（硬件视频层）与基础 HTML DOM 错位，导致视频区域漏出底色白块。v2.8 在舞台集成模式与悬浮卡片模式中全面补齐 `DWM_TNP_RECTSOURCE` 源坐标精准绑定，确保视频图层 100% 映射呈现；
   - **清除破坏性的 `showMinimized()` / `showNormal()` 焦点抢占逻辑**：移除了先前在 `forceShow()` 中未取得前台时调用的最小化兜底手段，杜绝 Windows DWM 下发最小化广播导致 Chrome 触发显存释放与视频交换链断开，全面升级为 Windows 官方推荐的 `AttachThreadInput` 协同线程焦点激活。

2. **设置窗口（SettingsDialog）美学重构与动态高度自适应**：
   - **消除滚轮滚动，全景自然呈现**：先前版本采用 520px 固定偏矮高度，导致标准屏幕下需要滚轮滚动才能看到全部 5 大设置卡片。v2.8 引入全新 `adjustDialogGeometry` 动态高度计算体系，根据卡片内容实际 `sizeHint` 自动撑开窗口高度（560~620px 黄金视觉比例），配合 500px 适度加宽，让开机启动、多屏偏好、外观主题、缩略图集成与高级配置 5 大卡片一次性自然收纳呈现，彻底免除滚轮操作；
   - **自适应高分屏与小屏幕保护**：高度自动对比鼠标所在屏幕工作区 `availableGeometry()`，留出充足安全边距；在常规 1080p、2K、4K 屏幕上自适应展开无滚轮，在极小屏幕或超高 DPI 缩放下仍保留弹性平滑滚动保护；
   - **遵循 macOS 26 细腻留白美学**：卡片内部文本垂直间距统一微调为 2px，主副标题紧凑呼应；卡片横纵边距比例精心重定，呈现纯正 macOS 系统设置面板质感。

3. **标准便携分发**：
   - 维持全集成极简发布规范，统一提供开箱即用的标准包 `SwitchTask.zip` 及 `SwitchTask.zip.sha256`。

---

## [v2.7] - 2026-11-06

### 🚀 SwitchTask v2.7 — YouTube 与 Chromium 网页视频 DirectComposition 硬件视频层深度修复 (YouTube Video Overlay & DirectComposition Hardware Layer Fix)

**SwitchTask** 正式发布 **v2.7** 版本！专门针对 Chrome / Edge 等 Chromium 浏览器在 YouTube 等网站播放视频时，切换界面中视频播放区域出现白色方块/无画面、未能实时播放的问题，进行了底层渲染调用与 Windows 遮挡穿透属性的深度根因修复。

#### 🌟 v2.7 核心修复与优化项
1. **根治 YouTube 网页视频播放区白块/白屏顽疾**：
   - **移除破坏性的 GDI 强制重绘**：深入排查发现，Chromium 浏览器的 HTML5 硬件加速视频（DirectComposition / MediaFoundation）与 Windows 传统 Win32 GDI 消息管线相互解耦。先前调用 `RedrawWindow(RDW_INTERNALPAINT)` 会强行派发 GDI `WM_PAINT`，导致网页 DOM 容器的底层白色背景画刷反复冲刷覆盖在 DirectComposition 视频表面上，从而导致 YouTube 播放区呈现纯白长方形；
   - **切换为零侵入轻量唤醒**：全面改用非阻塞空消息（`PostMessageW(hwnd, WM_NULL, 0, 0)`），仅在消息循环休眠时轻量唤醒，杜绝任何 GDI 冲刷破坏，让 Chromium 硬件视频呈现层不受干扰地实时输出。

2. **注入 `WS_EX_TOOLWINDOW` 穿透属性，防止 Chromium 误判全遮挡**：
   - 在 SwitchTask 主窗口初始化时显式赋予 `WS_EX_TOOLWINDOW` 样式；
   - Chromium 内核的 `NativeWindowOcclusionTrackerWin` 原生遮挡检测逻辑中，对携带 `WS_EX_TOOLWINDOW` 的工具视窗执行自动过滤与穿透判定。由此彻底杜绝 SwitchTask 弹出时 Chromium 将后台 Chrome 误判为“全遮挡（Occluded）”而主动暂停并卸载硬件视频渲染层的问题。

3. **净化 DWM 缩略图心跳管线**：
   - 移除不必要的 `fVisible` 瞬时开关脉冲，直接由 DWM 硬件管线连续渲染，保障视频流在舞台面板与悬浮视窗中真正达到 60fps 丝滑实时同步。

4. **标准化便携发布**：
   - 保持极简分发结构，统一以标准全能包 `SwitchTask.zip`（含 SHA256 校验文件）分发，解压即用。

---

## [v2.6] - 2026-11-06

### 🚀 SwitchTask v2.6 — Chrome / 网页全屏与视频播放实时缩略图与 DirectComposition 渲染深度优化 (Live Video Thumbnail & DirectComposition Resync Release)

**SwitchTask** 正式发布 **v2.6** 版本！针对 Chromium 内核（Google Chrome、Microsoft Edge 等）在视频播放、全屏播放状态下缩略图黑屏、不实时刷新的痛点问题，进行了底层 DWM 硬件加速合成管道、DirectComposition 重定向纹理与渲染管线唤醒的深度优化。

#### 🌟 v2.6 核心修复与优化项
1. **解决 Chrome / Edge 视频全屏与硬件加速播放下缩略图偶发黑屏**：
   - **MPO / DirectFlip 解除延迟同步**：当 Chrome 处于视频播放或全屏时，Chromium 会启用 DirectFlip 与 MPO（Multi-Plane Overlay，多平面叠加）绕过 DWM 合成直接向显示器输出。SwitchTask 呼出激活时，Windows DWM 会强制 Chrome 退出 MPO 并重建 DirectComposition 重定向表面，此过程存在 50~120ms 延时。SwitchTask 新增在注册缩略图 ~120ms 时自动触发单次无感知 DWM 纹理重新绑定脉冲（`fVisible` 脉冲刷新），彻底解决初始画面捕获为空白黑屏的顽疾；
   - **物理矩形兜底机制**：针对全屏视频播放时 DWM 源尺寸查询返回 0x0 的极端情况，自动回退利用物理窗口矩形计算最佳居中比例，杜绝画面变形与塌陷。

2. **解决非前台渲染冻结，实现全屏与视频播放 100% 实时流动**：
   - **Chromium 原生窗口遮挡节流（Native Window Occlusion Throttling）唤醒**：Chrome 检测到窗口失去焦点（`WA_INACTIVE`）时会冻结/降低后台视频帧渲染。SwitchTask 引入轻量级渲染唤醒管线（`Util::nudgeWindowRendering`），向目标窗口及其子渲染句柄投递安全非阻塞的内部重绘脉冲，促使 DirectComposition 交换链持续 Present 输出新帧；
   - **~16fps 轻量级 DWM 心跳刷新机制**：在 SwitchTask 弹出期间，以极低系统开销（纯内核态 syscall，每次仅约 5 微秒）持续驱动缩略图属性刷新，确保 Chrome 播放 Bilibili、YouTube、全屏视频或直播时，舞台与悬浮窗内画面均呈现流畅实时的动态视频流。

3. **零后台开销保障**：
   - 心跳定时器严格绑定 SwitchTask 面板可见生命周期，在切换完成、面板隐藏或销毁时立即主动注销停止，日常待机与后台零 CPU / GPU 额外占用。

4. **标准化一键发布**：
   - 保持极简分发结构，统一提供预配置 Qt 运行库的便携标准包 `SwitchTask.zip`（含 SHA256 校验文件），开箱即用。

---

## [v2.5] - 2026-11-05

### 🚀 SwitchTask v2.5 — 方案 2 舞台集成默认首选与全链路性能深度优化 (Stage HUD Default & Performance Optimization Release)

**SwitchTask** 正式发布 **v2.5** 版本！全面将「**方案 2：macOS 26 舞台集成面板（Integrated Stage HUD）**」升级为开箱即用的默认首选交互体验，并在底层架构、DWM 硬件加速合成管道、内存资源开销以及视觉微细节上进行了全链路深度性能优化。

#### 🌟 v2.5 核心新特性与优化项
1. **方案 2（macOS 26 舞台集成面板）全面升级为默认设置**：
   - 默认启用宽屏中央舞台集成 HUD，开箱即拥有大气直观的窗口切换视野与沉浸感；
   - 界面设置窗口分段控制器全面对齐：`[ 舞台集成 (推荐) | 悬浮卡片 | 关闭 ]`；
   - 新旧配置文件无缝兼容回退，默认绿色配置开箱即享舞台集成效果。

2. **DWM 缩略图生命周期与 IPC 传输深度调优**：
   - **同窗口句柄复用优化**：切窗时增加目标句柄命中比对，若切换前后窗口相同则跳过多余的注销与再注册，避免 Windows DWM 进程间跨进程 IPC 重复创建开销；
   - **高防抖宽高比计算兜底**：在 GPU 驱动初次返回尺寸未就绪（0x0）时，自动回退利用 `GetWindowRect` 物理矩形计算宽高比，杜绝缩略图塌缩；
   - **物理渲染边界硬防线**：在 `DwmUpdateThumbnailProperties` 传递物理像素前增加 `rcDest` 零宽度与负矩形校验，杜绝任何 `E_INVALIDARG` 隐患。

3. **零内存开销按需懒加载（Lazy Initialization）**：
   - 重构方案 1 `ThumbnailPopupWidget` 实例分配策略：由启动时急迫分配改为用户切实启用悬浮模式时按需懒加载；
   - 在方案 2 舞台集成模式下系统运行零多余 Top-Level 原生窗口句柄，节省操作系统资源。

4. **macOS Stage Manager 质感微打磨与自适应居中算法**：
   - 舞台底盘引入 Apple 式暗调内嵌舞台井深度光影（双层径向/线性漫反射暗调过渡）与 1px 内切漫反射微光线；
   - 舞台几何排版重构：舞台宽度严格根据面板实际最终宽度动态自适应夹取（340px ~ 540px），确保在少量应用（如 2~3 个窗口）或多应用（10+ 窗口）时舞台皆呈现绝对像素级对称居中；
   - 优化空状态提示与高对比文字可读性，窗口最小化或无前台绘制时呈现柔和中灰提示。

5. **方案 1 悬浮卡片屏幕边缘防遮挡智能翻转（Flip-below）**：
   - 当任务栏位于屏幕顶部或切换器贴靠屏幕上边缘导致上方空间不足时，悬浮缩略图卡片智能自动翻转至图标下方呈现，杜绝遮挡图标。

6. **标准化轻量发布**：
   - 精简分发资产结构，统一以标准全能包 `SwitchTask.zip` 分发（默认开启方案 2 舞台集成，内含 Qt 运行环境，解压即用）。

---

## [v2.4] - 2026-11-05

### 🎨 SwitchTask v2.4 — macOS 26 专属实时窗口缩略图与双方案对比发布 (Live Thumbnail & Stage HUD Release)

**SwitchTask** 正式发布 **v2.4** 重磅功能与美学升级！基于 macOS 26 设计哲学与 Windows DWM 硬件加速合成器，全面引入真正的 60fps 实时窗口缩略图预览系统。本次更新不仅在图形渲染与架构上完全实现零 CPU 占用，更原生提供两种精心打磨的交互美学形态，并在发布区同步推出双预置版本供实际体验对比。

#### 🌟 v2.4 核心新特性与设计规范
1. **方案 1：macOS 26 悬浮胶囊卡片预览（Floating Preview Island，默认推荐）**：
   - 当在切换器中选择或鼠标悬停在应用图标上时，在该图标正上方平滑浮现独立的悬浮预览卡片；
   - 深度融合 macOS 26 核心质感：深石墨半透明通透底色（`Theme::panelFill()`）、Win11 硬件级亚克力毛玻璃材质（`setWindowBlur`）、$n=5$ 超椭圆方圆角微光描边与内侧顶部细受光缘；
   - **动态焦点跟随动效**：支持在连续按 Tab 或方向键选择时，预览卡片以 110ms `OutCubic` 缓动平滑水平滑移至对应图标正上方，流畅灵动；
   - **绝对免激活安全保障**：显式注入 `WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW` 与 `Qt::WA_ShowWithoutActivating`，确保预览浮窗永远不抢夺键盘与鼠标焦点，杜绝 Alt+Tab 连按打断；
   - 保持 SwitchTask 原版紧凑 Dock 胶囊条的轻盈小巧，随用随现。

2. **方案 2：macOS 26 舞台集成面板（Integrated Stage HUD）**：
   - 类似 macOS Stage Manager（台前调度）与大尺寸交互中心，切换器主面板垂直加高一体成型；
   - **居中高清舞台**：在底栏图标区上方开辟常驻中央舞台（Stage Card），内嵌微磨砂暗凹槽背景与 1px 优雅微光边框；
   - 随当前选中窗口实时切换舞台内的高清 DWM 画面，开阔直观、沉浸感拉满。

3. **原生 Windows DWM 硬件加速合成引擎（Zero CPU Overhead）**：
   - 彻底淘汰卡顿、延迟、高耗电的传统 GDI 截图轮询机制，直接基于 Windows 桌面窗口管理器 DWM Thumbnail API（`DwmRegisterThumbnail` / `DwmUpdateThumbnailProperties`）；
   - 由 GPU 显存合成器直接向目标区域投影源窗口画面，即使目标窗口正在播放 4K 视频或运行三维游戏，缩略图画面依然流畅同步播放，CPU 占用稳定为 0%；
   - 具备完备的生命周期闭环：切窗即注销、弹窗隐藏与析构即时释放全部 DWM 句柄，杜绝任何句柄泄漏与显存残留。

4. **8K 超清感知与长宽比等比动态适配（Letterbox / Aspect Fit）**：
   - 自动查询源窗口真实宽高比例（`DwmQueryThumbnailSourceSize`），无论面对超宽带鱼屏、16:9 宽屏还是手机模拟器等竖屏窗口，均智能等比自适应居中缩放，绝不拉伸挤压变形；
   - 换算物理渲染矩形（`rcDestination`）时严格对齐 Per-Monitor V2 浮点无损动态像素比（`devicePixelRatioF()`），在 125%、150%、200% 至 400% 任意高 DPI 显示器上均保持绝对清晰与准确贴合。

5. **macOS 26 设置中心胶囊分段选择器（一键无缝切换）**：
   - 在 `SettingsDialog` 设置窗口新增专属卡片，配备原生的三段式 `MacSegmentedControl`（`悬浮卡片 (推荐)` / `舞台集成` / `关闭`）；
   - 设置后即时生效，无需重启程序，可在两个方案之间随时无缝切换。

6. **CI/CD 自动化双包打包与分发流水线**：
   - GitHub Actions 自动构建工作流全面升级，发布时自动打包生成两个预先配置好的独立压缩包：
     - 📦 `SwitchTask-PopupPreview.zip`（预设方案 1：悬浮卡片预览）
     - 📦 `SwitchTask-IntegratedPreview.zip`（预设方案 2：舞台集成预览）
     - 📦 `SwitchTask.zip`（标准全能安装包）
   - 各自配备独立的 `.sha256` 校验和文件，方便用户直接下载对比。

---

## [v2.3] - 2026-10-26

### 🛡️ SwitchTask v2.3 — 全链路安全加固与鲁棒性防御升级 (Security & Hardening Release)

**SwitchTask** 正式发布 **v2.3** 安全加固里程碑更新！全面修复与防御潜在的安全与可靠性隐患，严格闭环自动更新校验链，免疫 DLL 与二进制劫持，消除批处理退出竞态与手势误操作风险，带来更坚固、更安心的纯绿色便携体验。

#### 🌟 v2.3 核心加固与优化特性
1. **自动更新完整性严格闭环（Fail-Closed SHA-256 强制校验）**：
   - 彻底修复当更新资产未提供哈希或格式异常时静默放行的 Fail-Open 缺陷，实行严格的 Fail-Closed 强制中断与安全拦截策略；
   - 补充多层校验和兜底识别机制（支持 GitHub Asset 原生元数据摘要及 Release 说明正文中的 SHA-256 提取）；
   - CI/CD 自动构建工作流全面升级，每次发布自动同步生成并上传标准的 `SwitchTask.zip.sha256` 校验和文件，双重保障产物完整性与防篡改。
2. **免疫 DLL 劫持与无绝对路径可执行文件搜索劫持（Binary Planting Defense）**：
   - 在程序入口处显式启用 `SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32 | LOAD_LIBRARY_SEARCH_APPLICATION_DIR)` 与 `SetDllDirectory(L"")`，彻底移除非安全的当前工作目录搜索顺序，全面免疫外部恶意 DLL 注入；
   - 将配置文本编辑器（`notepad.exe`）与计划任务清理（`schtasks.exe`）调用全面升格为绝对系统路径定位，杜绝同目录伪装可执行文件被恶意利用。
3. **更新替换批处理（`copy.bat`）鲁棒性重构与进程竞态免疫**：
   - 根除旧版仅固定等待 1 秒导致的主程序文件锁定访问拒绝错误，引入原生进程退出状态探测与自动重试拷贝机制；
   - 改由 `QProcess::startDetached` 直接拉起 `cmd.exe /c` 执行更新脚本，规避 ShellExecute 在安全受限环境下的脚本关联失效；
   - 强化批处理中临时文件与解压目录的条件删除保护（`if exist ...`），确保升级过渡万无一失。
4. **任务栏滚轮手势优化（消除全局鼠标拖拽误触风险）**：
   - 缩减触发缩略图刷新防闪烁的物理模拟按键保持时间（由 200ms 压缩至 35ms 即时释放），彻底消除用户在滚动后快速移动光标误触发系统全局文件/窗口拖拽（Drag-and-Drop）的安全隐患。
5. **原子内核互斥体单实例保护（Named Mutex）**：
   - 升级 `SingleApp` 单实例实现，采用 Windows 原生内核命名互斥体（`CreateMutexW`）取代原共享内存机制，从根源上消除 TOCTOU 竞态并实现进程崩溃时由内核自动回收无残留。
6. **CMake 编译器与链接器安全选项全面加固**：
   - MSVC 编译期全面注入 `/GS`（栈缓冲区安全检查）与 `/guard:cf`（控制流完整性保护 Control Flow Guard）；
   - 链接期显式注入 `/DYNAMICBASE`（高熵 ASLR 地址空间随机化）、`/HIGHENTROPYVA`、`/NXCOMPAT`（数据执行保护 DEP）及控制流检查，全面对齐现代原生软件工业级安全基线。

---

## [v2.2] - 2026-10-25

### 🚀 SwitchTask v2.2 — 纯绿色便携化收敛与零目录外文件残留保障

**SwitchTask** 发布 **v2.2** 维护更新！深入践行“纯绿色免安装”规范，全链路阻断任何向宿主系统其他路径产生临时文件或垃圾残留的行为。

#### 🌟 v2.2 核心优化特性
1. **彻底清理历史计划任务模块（Zero Temp Residue）**：
   - 彻底移除旧版遗留的 `ScheduledTask` 模块源码及工程编译依赖；
   - 根除其使用 `QTemporaryFile` 在 `%TEMP%` 目录下生成 `SwitchTask_schtasks_XXXXXX.xml` 临时文件的行为；
   - 杜绝启动 PowerShell 子进程查询用户 SID 及其在系统中留下的 ConsoleHost 历史记录文件；
   - 自启动关闭操作改用轻量静默的 `schtasks /delete` 指令直接清理旧任务，全程零文件落地。
2. **清理废弃系统路径与临时文件头依赖**：
   - 清除 `ConfigManager.h` 中残留的 `<QTemporaryFile>` 与 `<QStandardPaths>` 废弃包含，配置系统纯粹直达程序所在目录。
3. **更新链路临时下载文件全生命周期闭环**：
   - 为更新对话框（`UpdateDialog`）补充析构函数中的未完成下载清理与取消逻辑，防止下载中断或窗口关闭导致临时包残留；
   - 补充解压失败时的损坏包即时清理机制。
4. **严格保障产生的所有文件仅限本文件夹内**：
   - 无论是 `config.ini`、更新解压中间目录 `_extract` 还是升级批处理 `copy.bat`，全部严密限制在程序自身目录；
   - 全面更新 `README.md` 文档说明，纠正历史残留的 `%APPDATA%` 回退说明。

---

## [v2.1] - 2026-10-17

### 🚀 SwitchTask v2.1 — 在线自动更新链路验证与绿色无感升级升级版

- **在线热更新管道验证与生命周期优化**：
  - 验证应用内一键下载、批处理解压覆盖与更新自证校验链路（`verifyUpdate`）；
  - 巩固便携式绿色免安装架构下的无缝更新平滑过渡体验；
  - 保持配置 `config.ini` 与用户偏好在跨版本自动替换中的 100% 完好延续。

---

## [v2.0] - 2026-10-17

### 🚀 SwitchTask v2.0 — 全面迈入纯绿色非管理员时代 & 切换器实时对称重排 & 紧凑高质感 UI 进化

**SwitchTask** 正式发布 **v2.0** 重大更新！本次更新彻底重构了权限与自启动架构，实现了 100% 纯绿色便携化；同时攻克了切换器关窗时的动态对称布局难题，并将托盘菜单与设置中心全面升级为高清晰度、紧凑现代的 macOS 级排版。

#### 🌟 v2.0 核心更新特性
1. **彻底关闭管理员权限依赖（asInvoker 纯标准用户模式）**：
   - 移除所有对管理员权限（Elevated/UAC）的强制要求与弹窗提示；
   - 链接器嵌入 `/MANIFESTUAC:level='asInvoker'`，杜绝系统提权弹窗与权限继承问题；
   - 开机自启全面回归当前用户注册表机制（`HKCU\Software\Microsoft\Windows\CurrentVersion\Run`），不再依赖 Windows 任务计划程序（`schtasks`），启动即刻就绪。
2. **实时纯绿色便携模式（Zero Residue）**：
   - 配置文件 `config.ini` 始终 100% 锁定在软件自身的应用程序目录下生成与读取；
   - 彻底移除对 `%APPDATA%` 的回退机制以及写权限探测临时文件，保证删除软件文件夹后不在系统中残留任何死链与垃圾文件。
3. **切换器关窗实时动态重布局（重现完美对称外观）**：
   - 彻底修复鼠标中键或 `Ctrl+W` 关闭窗口后右侧遗留空白缺口的排版不对称问题；
   - 引入动态几何重排机制（`relayoutGeometry`）：关窗后根据当前剩余条目总数与最大标题宽度，实时刷新面板尺寸并自动重新锁定屏幕中心，剩余图标瞬间向中心平滑收拢，时刻保持绝对对称的美感。
4. **系统托盘弹出窗口与菜单精致紧凑化（12px 700 字重）**：
   - 托盘菜单默认字体规范升级为 `font_size = 12.0px` 与 `font_weight = 700`（Bold），视觉像素凝聚力更强、字骨扎实清晰；
   - 托盘右键菜单全面紧凑化：内边距与条目间距收紧，顶部品牌状态卡片高度由 58px 压减至 50px；
   - 设置窗口（`SettingsDialog`）尺寸由 520x580 精致收拢至 480x520（最小 460x500），卡片与边距紧凑排布，呈现纯正 macOS Menu Bar Extra 质感。

---

## [v1.0] - 2026-10-16

### 🚀 SwitchTask v1.0 — 正式里程碑发布版 (Official Release)

**SwitchTask** 正式迎来 1.0 里程碑版本！本项目是一款专为 Windows 10 / 11 打造的 macOS 风格窗口切换与交互中心，深度融合 Apple 原生设计语言与 Windows 强大系统底座，集极致美学、毫秒级流畅与高度定制于一体。

#### 🌟 核心功能特性一览
1. **`Alt+Tab` 极速切换体验**：
   - 独立窗口单项展示，按最近使用（MRU）严谨时序智能排序；
   - 支持 `Shift` 反向切换、松开 `Alt` 保持面板常驻，`Enter`/空格确认，`Esc`/外击取消；
   - `Ctrl+Alt+Tab` 拦截系统原生切换器，保持一致的交互手感；
   - 底部任务标题绝对居中展示，自适应宽度计算，智能中段省略截断，彻底消除横向跳动。
2. **高效键鼠流协同交互**：
   - **悬停即聚焦**：鼠标掠过图标即刻更新底部标题与选中态；
   - **一键极速关窗**：鼠标中键或 `Ctrl+W` 直接向目标窗口发送安全关闭请求；
   - **置顶预览与最小化**：滚轮在图标上滑动（↑ 置顶预览 / ↓ 最小化），或使用方向键 `↑`/`↓` 以及 Vim 风格快捷键（`H`/`J`/`K`/`L`）；
   - **多实例快速轮换**：``Alt+` `` 键实现同应用多窗口极速循环遍历。
3. **macOS 26 专属视觉与现代控件体系**：
   - **深浅色自适应亚克力毛玻璃**：HUD 面板、托盘菜单、设置与更新窗口全量跟随系统深浅模式无缝切换，配备 Win11 12px 优雅圆角；
   - **连续曲率超椭圆方圆角**：n=5 黄金曲率马卡龙婴儿蓝选中底，饱满圆润零折痕；
   - **现代化设置中心（SettingsDialog）**：Hero 高清 Squircle 大图标标牌、Apple Traffic Green 原生胶囊滑动开关（`MacToggleSwitch`）、分段胶囊选择器（`MacSegmentedControl`）、类别方圆角徽章与弹性 `QScrollArea` 容器保护（杜绝任何文本截断）；
   - **自绘悬浮气泡通知（MacToast）**：彻底取代 Win11 原生弹窗，亚克力通透毛玻璃、无焦点抢占（`WA_ShowWithoutActivating`），呈现无感静音交互；
   - **系统托盘微浮岛菜单**：专属两行式品牌状态卡片、178px 极窄紧凑尺寸、27px 黄金文本对齐列与 Apple 高饱和系统蓝勾选标。
4. **8K 超清感知与系统级兼容性能**：
   - 显式启用 Windows Per-Monitor V2 与 PassThrough 浮点无损缩放，全面适配 4K（200%~250%）至 8K（300%~400%+）超高分辨率显示屏；
   - 全链路 Retina 物理像素动态渲染（`devicePixelRatioF`），字字清晰，图标锐利；
   - 智能识别 QQ 多开会话并叠加头像徽标；无缝支持任务管理器等高权限窗口平滑切换；
   - 内置安全自动更新检查链路与多屏智能定位。

---

## [v1.29] - 2026-10-16

### 🎨 SwitchTask v1.29 — 系统托盘弹出窗口对号与文字间距黄金优化 & 178px 极窄尺寸蜕变

- **系统托盘弹出窗口排版几何深度优化**：
  - **消除对号与文字间的悬空鸿沟（间隙由 12px~15px 缩减至 6px~7px）**：
    - 针对 `QMenu::indicator` 与 `QMenu::item` 文本对齐列进行精准微调，消除之前宽屏遗留的 38px 冗余左缩进；
    - 菜单项文本起始缩进由 `38px` 紧凑优化至 **`27px`**（节省 11px 左侧占位）；
    - 对号指示器左外边距由 `14px` 优化至 **`9px`**，右侧内边距由 `22px` 优化至 **`16px`**；
    - 对号与“开机自启动”、“跟随鼠标所在屏幕”等文字形成紧密有机的视线流转，完全契合格式塔亲密性原则与 macOS HIG 原生排版准则；
  - **菜单窗口尺寸进一步极限瘦身**：
    - 主托盘菜单 `min-width` 由 `195px` 进一步收紧至 **`178px`**（整体面积再收缩近 9%）；
    - 顶部品牌状态卡片与底部选项严丝合缝，呈现出纯正 Apple 级精美高挑的微浮岛质感。

---

## [v1.28] - 2026-10-16

### 🎨 SwitchTask v1.28 — 系统托盘弹出窗口 macOS 极简美学瘦身（移除版本号与快捷键标注，宽度深度收紧 28%）

- **系统托盘弹出窗口极致瘦身与紧凑排版优化**：
  - **去除 `Ctrl+Q` 快捷键标注，消除 Qt 强制占位列**：
    - 消除 `QMenu` 对快捷键文本列的强行占位机制，彻底移除右侧无意义的空白间隔（约 50px~70px）；
    - 消除仅菜单打开时生效的伪全局快捷键误解，交互更加纯粹直觉；
  - **移除托盘顶部卡片中的版本号徽标（回归 Apple HIG 规范）**：
    - 依据 macOS 状态栏人机交互指南，托盘菜单聚焦于高频核心操作，去除常驻版本号干扰；
    - 版本号统一收拢至设置窗口（`SettingsDialog`）顶部的 8K Hero 品牌徽标胶囊中，点击托盘卡片即可优雅查阅；
    - 顶部品牌卡片第一行纯粹呈现 `[18px 连续曲率应用图标] + SwitchTask 品牌名`，排版重心更加平衡舒展；
  - **菜单窗口尺寸大幅缩减（瘦身 ~28%）**：
    - 主托盘菜单 `min-width` 由 `268px` 紧凑收缩至 **`195px`**；
    - 显示器设置子菜单 `min-width` 由 `220px` 优化收缩至 **`165px`**；
    - 菜单视界面积缩减近 30%，整体呈现高挑、精致、轻盈的 macOS 原生悬浮岛质感。

---

## [v1.27] - 2026-10-16

### 🛠️ SwitchTask v1.27 — 彻底解决设置窗口字体高度不足与卡片内容挤压缺陷（弹性 QScrollArea 容器 + 消除双重内边距 + 高度保护）

- **彻底修复设置窗口中部分字体高度不够、内容被压缩挤压的排版缺陷**：
  - **根本原因诊断**：
    1. **高度预算不足与刚性约束冲突**：原设置窗口设定固定高度 `520px`，而在容纳顶部标题栏（38px）、Hero 品牌横幅（46px）、4 张内嵌卡片及底部按钮行（42px）的场景下，尤其包含分段胶囊控件（固定高度 32px）与徽章（固定高度 28px）时，自然所需高度已达 540px+；Qt 布局引擎在无足够垂向空间时强行压缩文本 `QLabel`，导致下行字母（如 `g`、`p`、`y`）和汉字底部被截断裁剪；
    2. **QSS 与 C++ 双重内边距累加挤压**：原 `Theme.h` 中针对 `#macCard` 声明了 `padding: 9px 12px;`，而各卡片内部 C++ 布局又设定了 `setContentsMargins(12, 10, 12, 10)`，两层内边距叠加使每张卡片垂向空间被空耗 40px+，剧烈压缩了文本标签可用高度；
    3. **缺少自动换行保护与行间距过紧**：“切换器呼出显示器偏好”和“界面外观主题”副标题在窄宽或大字号下未开启 `setWordWrap(true)`，且垂直布局 spacing 仅 2px，导致基线与标题严重冲突重叠。
  - **弹性可平滑滚动容器架构（QScrollArea）**：
    - 将顶部标题栏（`MacTitleBar`）与底部按钮行（“检查更新...”、“完成”）分别固定于窗口顶端与底端，中部 4 张设置卡片及 Hero 标牌完整包裹于无边框透明 `QScrollArea#settingsScrollArea` 中；
    - 窗口基准尺寸升级为 `520px × 580px`，在 1080p、2K、4K、8K 常用分辨率下卡片完整呼吸舒展展示，不触发滚动条；
    - 在高系统 DPI（如 175%~300% 缩放）、极大无障碍字体或紧凑屏幕下，自动激活 macOS 26 专属 6px 细致半透明滚动条，保障**所有文本永不被裁切、永不挤压变形**；
  - **消除 QSS 双重内边距膨胀**：
    - 清除 `Theme.h` 中 `#macCard` 的 CSS 冗余 `padding`，由 C++ 布局 `contentsMargins(14, 12, 14, 12)` 实施单一、精确的边距控制，释放卡片内部可用垂直高度；
  - **文本换行保护与呼吸节律优化**：
    - 为开机自启、显示器偏好、外观主题、高级配置副标题以及 Hero 标牌全量开启 `setWordWrap(true)`；
    - 垂直文本间距由 2px 扩充至 4px，精简并凝练外观主题副标题文案（“切换器面板、托盘弹出窗口与自绘气泡主题”），排版呈现纯正 Apple 级通透层次感。

---

## [v1.26] - 2026-10-16

### 🎨 SwitchTask v1.26 — 对标 macOS 26 Tahoe 美学巅峰重构 & 8K 高 DPI 深度感知适配

- **全链路 8K 高 DPI 显示器与混合多屏深度感知**：
  - **启用 Windows Per-Monitor V2 与 PassThrough 无损缩放**：在应用入口显式注入 `DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2` 与 `PassThrough` 舍入策略，完美支持 4K（200%~250%）至 8K（300%~400%+）任意浮点缩放比例，告别界面模糊与字体抖动；
  - **Retina 级物理像素重绘**：设置窗口 Hero 图标、检查更新 48px 图标、托盘 18px 品牌图标及自绘气泡 32px 图标全量接入 `devicePixelRatioF()` 动态高清加载，在 4K/8K 屏幕下展现原生 1:1 视网膜清晰度；
  - **多屏混合 DPI 智能定位**：右下角定位算法全面兼容多屏混合分辨率，并深度尊重用户的主显示器/鼠标屏幕偏好；
- **系统托盘弹出窗口 macOS 26 专属视觉进化**：
  - **顶部品牌卡片微光交互**：悬停时呈现 Apple 经典的毛玻璃微光蓝边与深层反光，专属呼吸圆点升级为双层同心柔和氛围光晕环（`StatusDot`）；
  - **突破单一字号约束，打造大师级排版层次（Typographic Scale）**：品牌标题（13.5px Bold 700）、版本徽标（10.5px 磨砂胶囊）、运行状态行（11px Medium 550）、菜单功能项（12.5px Medium 550）形成和谐的视觉节律；
- **设置窗口（SettingsDialog）macOS 26 现代化卡片与交互重构**：
  - **顶部 Hero 品牌标牌**：置入 40px 高清 Squircle 大图标、15.5px 粗体应用名、版本胶囊徽标与 8K 引擎副标题；
  - **macOS 原生胶囊滑动开关（MacToggleSwitch）**：开机自启采用 Apple Traffic Green `#34C759` 胶囊开关与纯白旋钮，内置 160ms 缓动平滑动效；
  - **macOS 原生分段胶囊选择器（MacSegmentedControl）**：
    - 显示器偏好支持 `[ 跟随鼠标所在屏幕 (推荐) | 固定在主显示器 ]` 磨砂胶囊切换；
    - 外观主题支持 `[ 跟随系统 (自动) | 浅色模式 | 深色模式 ]` 三段式滑动指示器；
  - **macOS 风格类别方圆角徽章（MacCategoryBadge）**：
    - 启动偏好配天蓝色火箭徽章、显示器偏好配皇家紫屏幕徽章、外观偏好配暖日橙调色板徽章、高级配置配冷灰齿轮徽章。

---

## [v1.25] - 2026-10-16

### 🛠️ SwitchTask v1.25 — 修复设置窗口二次打开只显示毛玻璃无内容缺陷 & 架构重构

- **彻底修复设置窗口二次呼出只显示毛玻璃背景、内容消失的缺陷**：
  - **消除静态隐藏实例复用导致的渲染失效**：引入 `setAttribute(Qt::WA_DeleteOnClose)` 与 `QPointer<SettingsDialog>` 智能生命周期管理，关闭时彻底释放资源，二次打开时全新创建渲染，杜绝 translucent 窗口在隐藏/重显时 QBackingStore 与 DWM 亚克力区域脱节的问题；已打开状态下再次点击则智能提升置顶（`raise()` / `activateWindow()`）；
  - **对标 UpdateDialog 重构窗体自绘架构**：
    - 消除冗余嵌套的中间层 `QFrame* m_windowFrame`，窗口本体直接承载 `macWindowFrame` 命名与 `WA_StyledBackground`；
    - 新增 `paintEvent` 中 `drawPrimitive(QStyle::PE_Widget, ...)` 显式自绘，彻底保证毛玻璃与深浅色圆角衬底在任何生命周期下均可靠绘制；
    - 在 `showEvent` 准确调用基类 `QDialog::showEvent(event)`，保证布局引擎（QLayout）在展示时正确激活；
  - **控件状态刷新信号屏蔽（QSignalBlocker）**：
    - 在 `showEvent` 动态同步配置项（开机自启、显示器偏好、外观主题）时全量应用 `QSignalBlocker`，彻底阻断在展示过程中触发二次写配置文件与级联重绘；
- **托盘菜单安全关闭机制优化**：
  - 重构 `MenuHeaderWidget::handleClick()`，向上遍历并准确检索所属 `QMenu` 实例执行关闭，避免原先误调内部容器窗口 `close()` 导致菜单部件状态异常。

---

## [v1.24] - 2026-10-16

### 🎉 SwitchTask v1.24 — 新增 macOS 26 原生自绘悬浮气泡通知（MacToast）与零 Windows 弹窗沉浸体验

- **全面淘汰 Win11 系统消息弹窗，引入 macOS 26 原生自绘悬浮气泡（MacToast）**：
  - 新增 `MacToast` 专属通知组件，具备 DirectComposition / DWM 硬件级亚克力毛玻璃底色、Win11 12px 窗口平滑圆角与微光反光描边；
  - **无感交互（`WA_ShowWithoutActivating`）**：弹出时绝对不抢夺当前应用程序活动焦点，不打扰正在进行的任何打字或操作；
  - **抗锯齿矢量图标与状态徽标**：左侧 32px 方圆角应用图标叠加 14px 独立状态徽标（成功绿色 Traffic Green `#34C759` 对勾、信息蓝色 `#007AFF` 徽标、警告橙色 `#FF9500` 叹号）；
  - **平滑缓动动画与智能驻留**：入场平滑淡入（240ms），驻留 4.5s，离场平滑淡出；鼠标移入时自动暂停驻留计时，鼠标移出后 2 秒淡出；支持随时点击即刻关闭或执行回调动作。
- **软件更新完成自证全面接入 MacToast**：
  - 自动更新批处理替换文件并重启应用后，彻底告别 Windows 11 Action Center 消息气泡，直接在屏幕右下角呼出 macOS 26 原生更新成功气泡通知（`SwitchTask 更新成功 — 已成功升级至版本 vX.XX，新特性与优化已生效！`）。
- **后台新版本发现提醒全面接入 MacToast**：
  - 后台静默检查发现新版本时，改为弹出 macOS 26 专属气泡通知，单击气泡即可一键直达检查更新窗口。

---

## [v1.23] - 2026-10-16

### 🎉 SwitchTask v1.23 — 检查更新窗口全面 macOS 26 视觉与交互深度重构

- **macOS 26 黄金纵向比例卡片窗体（500×460）**：
  - 彻底淘汰原先 658×320 扁长带状比例，重构为 **500px × 460px** 的经典 macOS 模态窗口比例，垂直视觉重心稳固、留白通透。
- **macOS 原生 Hero 头部品牌区域**：
  - 左侧置入 **48×48 连续曲率方圆角应用大图标（Squircle）**，呈现细腻高清的原生质感；
  - 右侧排布粗体应用标题与动态状态胶囊（**「检查中...」** 灰色胶囊、**「发现新版本」** Apple Blue 高亮胶囊、**「已是最新」** Traffic Green 安全胶囊）；
  - 副标题展示动态版本对比基线（如 `当前安装 v1.22 ➔ 官方最新 v1.23` 及格式化发布时间）。
- **内嵌 Card 容器式更新日志与精致 Markdown 排版**：
  - 引入独立 `#card_notes` 磨砂卡片容器（`macCard`），顶部配有微光标签栏「更新说明与改进」与 Release Tag 胶囊；
  - 深度优化 QTextBrowser 内容排版，支持富文本多级标题、列表行距与等宽代码块高亮；
  - 配备 macOS 原生极细半透明滚动条（宽度 6px，悬停平滑高亮），彻底告别 Windows 原生粗灰滑块。
- **实时下载进度条与实时数据读数**：
  - 告别进度盲盒，新增实时下载数据提示行：`正在下载更新包... 12.4 MB / 32.8 MB (38%)`；
  - 进度条升级为 8px 高度高饱和 Apple Blue 圆角药丸进度条，进度饱满流畅。
- **自适应动作按钮组与全状态闭环**：
  - 底部左侧增加 **「在 GitHub 查看」** 动作按钮，支持一键在系统默认浏览器中打开对应的 Release 发布页；
  - 主按钮根据运行状态智能自适应：检测到新版本时为高亮 Accent Blue **「立即更新」**；当前已是最新时自动切换为 **「完成」**，一键即可优雅关闭窗口；
  - 重新检查按钮与下载流程完整互斥锁死，防止并发下载冲突。

---

## [v1.22] - 2026-10-16

### 🎉 SwitchTask v1.22 — 托盘弹出窗口完全 macOS 26 风格化与操作静音无扰重构

- **弹出窗口完全按照 macOS 26 风格设计，右下角贴靠定位**：
  - **红黄绿交通灯原生自绘标题栏（MacTitleBar）**：对标 macOS 26 窗口设计规范，提供红（关闭带 × 悬停字符）、黄（最小化）、绿（缩放切换）自绘矢量交通灯按钮，支持窗口无边框拖拽移动与居中标题排版；
  - **全界面贴靠屏幕右下角呼出**：全新 `MacTitleBar::positionBottomRight` 算法，动态感知鼠标所在显示器（或主显示器）的可用工作区（`availableGeometry()`），精准贴靠托盘右下角（边距 24px），在各类多屏与复杂任务栏布局下均能优雅弹出；
  - **亚克力毛玻璃与 12px 平滑大圆角**：弹出窗口均集成 DirectComposition / DWM 硬件级亚克力毛玻璃与 Win11 12px 窗口平滑圆角，配合双层描边与深浅色模式自适应卡片（`macCard`）。
- **全新 macOS 26 独立设置窗口（SettingsDialog）**：
  - 点击托盘菜单「设置...」或顶部品牌卡片时，不再打开 notepad，而是弹出沉浸式 macOS 26 风格设置面板；
  - 模块化分类卡片排版：
    - **系统开机启动**：即时勾选开机自启动；
    - **窗口切换器呼出显示器**：单选切换「跟随鼠标所在屏幕 (推荐)」或「固定在主显示器」；
    - **界面外观主题**：单选快速切换「跟随系统」、「浅色模式」、「深色模式」，并即时生效；
    - **排版与字体规范**：展示全界面采用的微软雅黑 Bold 700 规范与 268px+ 宽屏自适应说明；
    - **底部动作工具栏**：提供「打开 config.ini」快捷编辑配置文件、「检查更新...」跳转以及「完成」关闭按钮。
- **「检查更新」窗口（UpdateDialog）全面 macOS 26 化**：
  - 移除旧式 Win32 边框，改为 macOS 26 无边框交通灯窗口，居中标题、深浅色卡片式 Release Notes 展示，右下角对齐；
  - 按钮文案中文化（「立即更新」、「重新检查」），主按钮高亮 macOS Accent Blue，次按钮轻量磨砂。
- **托盘菜单功能操作全面静音无扰（消除 Win11 消息窗口气泡）**：
  - 彻底移除托盘菜单中在勾选或取消「开机自启动」、「显示器设置」及修改配置时的系统通知气泡（Windows 11 Toast 消息窗口）；
  - 状态切换静默即时生效，绝不打扰用户当前工作流，带来纯正 macOS 菜单即选即用的宁静体验。

---

## [v1.21] - 2026-10-16

### 🎉 SwitchTask v1.21 — 托盘弹出窗口设计美学全面升级（对标 Tcursor 2.5.2）

- **顶部专属品牌状态卡片全面展开（两行式 macOS 原生 Menu Bar Extra 状态卡片）**：
  - 深度参考 Tcursor 2.5.2 托盘美学设计，将托盘菜单顶栏重构为**两行式专属品牌状态卡片**；
  - **第一行**：左侧 18px 方圆角应用图标 + 加粗排版 `SwitchTask` 品牌名（Bold 700 微软雅黑），右侧居右排版精细磨砂半透明版本徽标胶囊（`v1.21`）；
  - **第二行**：专属高精度抗锯齿绿/橙实时呼吸圆点（Traffic Green `#34C759`）+ Bold 700 粗体运行状态文本（`运行中 · 快捷切换就绪`）；
  - **独立温润衬底与交互反馈**：卡片拥有独立的 macOS 风格圆角（7px）微光温润衬底与精致极细描边，鼠标悬停呈现高亮交互反馈，单击卡片即可一键打开配置文件/设置；
  - 底部配合极细微光分割线优雅收尾，彻底消除挤压变形，提供纯正系统级质感。
- **托盘菜单扩展至 268px+ 宽屏黄金比例布局**：
  - 引入 268px+ 宽屏黄金比例规范（`min-width: 268px`），彻底消除菜单右侧空白与内容局部拥挤截断，横向视觉舒展大气。
- **统一全量菜单 38px 文本基准列与舒适对号间距**：
  - 重构全量菜单条目对齐标尺，统一文本起始列至 **38px**；
  - 优化勾选指示器坐标，垂直居中置于胶囊内侧 `14px`，使对勾与条目文本之间拉开 **12px+ 舒适间距**；
  - 彻底解决传统菜单中勾选对号挤压截断、文字偏左的视觉瑕疵，无论条目是否勾选，所有文字行完全垂直对齐。
- **浅色模式勾选标记升级为 Apple 原厂高饱和系统蓝**：
  - 浅色模式勾选标记矢量对勾升级为经典的 Apple 原厂系统蓝（`#007AFF`），选中悬停态纯白反白（White Indicator），深浅模式下均具备极高的清晰度与对比度。

---

## [v1.20] - 2026-10-15

### 🎉 SwitchTask v1.20 — 托盘右键菜单文案与字体全面汉化、弹出窗口默认微软雅黑 Bold

- **托盘右键菜单文案与通知全面汉化**：
  - 托盘右键菜单条目全面规范汉化为简体中文（「检查更新...」、「设置...」、「开机自启动」、「显示器设置」（含「主显示器」/「跟随鼠标」）、「退出 SwitchTask」）；
  - 托盘图标鼠标悬停提示文案、更新可用提醒气泡及操作状态通知同步中文化，贴合国内用户的原生中文桌面交互体验。
- **托盘菜单默认字体升级为简体中文系统默认（微软雅黑）**：
  - 托盘菜单样式表默认字体族调整为 **`Microsoft YaHei UI`（微软雅黑）** 为第一优先级，无论英文字符还是中文字符均呈现稳健厚实、清晰易读的字形表现；
  - 在 `config.ini` 中的 `[menu]` 节增加 `font_family` 配置支持（默认回退至微软雅黑，允许用户自由修改为其它字体族）。
- **软件弹出窗口字体默认微软雅黑 Bold (700)**：
  - 窗口切换弹出器（`Widget` 底部标题标签）默认字体族调整为 **`Microsoft YaHei UI`（微软雅黑）**，字重默认加粗至 **Bold (700)**，标题字骨扎实、对比鲜明；
  - 更新窗口与应用程序全局 UI 默认字体统一规范为微软雅黑 Bold，界面视觉风格高度一致；
  - 完整保留 `config.ini` 中 `[label]` 节对弹出窗口字体族（`font_family`）、字重（`font_weight`）与字号（`font_size`）的自由定制能力。

---

## [v1.19] - 2026-10-15

### 🎉 SwitchTask v1.19 — 托盘菜单 macOS 26 品牌状态卡片、Bold 字重与交互美学重构

- **新增顶部专属品牌状态卡片（Header Card）**：
  - 深度参考最新 macOS（macOS 26 时代）系统级菜单设计语言，在托盘右键菜单顶部引入非激活态专属品牌 Header 行；
  - 采用 18px 连续曲率方圆角（Squircle）应用图标、加粗排版的 `SwitchTask` 品牌名与细腻磨砂版本胶囊（`v1.19`）；
  - 品牌卡片下方配合极细微光分隔线，既建立强烈的产品品牌归属感，又提供纯粹系统级的原生质感与视觉秩序。
- **字重默认加粗至 Bold (700)，保留自由定制能力**：
  - 响应视觉协调要求，托盘菜单字体字重默认由 500 (Medium) 提升为 **700 (Bold)**，彻底消除文字发虚单薄感，与主窗口大标题视觉厚度完美协调统一；
  - 完整保留 `config.ini` 中 `[menu]` 节的自定义选项，支持配置 `font_weight = bold/medium/normal/600/700` 及 `font_size`，满足多样化个性偏好。
- **浅色模式悬停升级为 Apple System Accent Blue**：
  - 浅色模式菜单悬停选中态升级为经典的 Apple 原厂高饱和系统蓝（`#007AFF`），搭配 100% 纯白字体高亮；
  - 勾选状态动态联动：在浅色高亮蓝色胶囊下，Checkmark 矢量对勾图标动态反白（White Indicator），彻底解决深色对勾在蓝色高亮背景下的对比度衰减问题；
  - 深色模式保持极简纯净的微光白半透明胶囊（`rgba(255, 255, 255, 34)`）配纯白高亮字。
- **菜单交互快捷键标准化**：
  - “Quit SwitchTask” 条目增加系统标准 `Ctrl+Q` 快捷键文本右对齐提示，交互体验更契合现代化桌面软件规范。

---

## [v1.18] - 2026-10-15

### 🎉 SwitchTask v1.18 — 托盘菜单字体加粗协调与字号微调

- **托盘菜单字体加粗升级**：
  - 将托盘菜单字体字重由默认的 400 Regular 提升至 500 Medium（并同步加入 `Microsoft YaHei UI` 字体备选），字骨饱满扎实，彻底解决此前文字偏细发虚、与主界面标题粗细不协调的问题；
  - 菜单字号由 12px 微调优化至标准的 13px，匹配 macOS 原生菜单字号标准，阅读舒适度大幅提升；
  - 条目垂直内边距同步微调为 6px，排版留白更从容自然。
- **支持 [menu] 个性化字体配置**：
  - 允许在 `config.ini` 中通过 `[menu]` 节的 `font_weight`（支持 400/500/600/700 等）和 `font_size` 自由定制托盘菜单字重与大小，满足不同屏幕与显示偏好。

---

## [v1.17] - 2026-10-15

### 🎉 SwitchTask v1.17 — 托盘菜单 macOS 美学与交互细节全面升级

- **指示器原生化（Checkmark）**：
  - 彻底移除旧式单选框空心圆圈轮廓，未选中项保持纯净极简留白；
  - 勾选状态引入高清晰度矢量 Checkmark 对勾图标（适配深浅色模式），完美符合 macOS HIG 菜单规范。
- **毛玻璃透通度与质感重塑**：
  - 调整菜单背景不透明度至 78%~80%（深色模式 `QColor(32, 32, 36, 198)` / 浅色模式 `QColor(248, 248, 250, 204)`），消除以往接近实心的沉闷感，充分唤醒底层磨砂毛玻璃透光层次。
- **高亮悬停胶囊细腻微调**：
  - 悬停高亮胶囊圆角由 7px 优化为克制平滑的 5px，内边距规范为上下 5px、左右平衡排版；
  - 深色模式采用 macOS 经典的柔和微光白胶囊（`rgba(255, 255, 255, 34)`）配纯白高亮字；浅色模式采用品牌马卡龙蓝与高对比度文字，视觉呼吸感极佳。
- **现代排版字体栈**：
  - 菜单全局声明 `"Segoe UI Variable Text", "Segoe UI"` 现代字体序列，排版精致细腻，彻底告别 Windows 旧式缺省字体。
- **HIG 菜单文案与层级规范**：
  - 需打开交互窗口的项规范追加省略号（`Check for Updates...`、`Settings...`）；
  - 退出项标准命名为 `Quit SwitchTask`；
  - 移除标题中夹带的彩色 Emoji 符号，按功能类型规范划分三段式逻辑分组分割线。

---

## [v1.16] - 2026-10-15

### 🎉 SwitchTask v1.16 — 视觉缺陷修复与连续曲率方圆角调优

- **修复背景多余透明外框与重影现象**：
  - 彻底排查并修复 Windows 11 DWM 系统背景材质（`DWMSBT_TRANSIENTWINDOW`）在 Qt 无边框透明窗口上与自绘圆角冲突、导致弹窗外层出现一层多余透明矩形阴影的问题；
  - 还原并稳固为经过深度兼容测试的毛玻璃合成通道（`SetWindowCompositionAttribute` / `ACCENT_ENABLE_BLURBEHIND`），窗口边缘清爽通透、零重影、零多余外框。
- **选中项方圆角连续曲率平滑重构**：
  - 解决此前单段三次贝塞尔曲线在两端硬衔接造成的折痕与切角视觉生硬问题；
  - 完美复现 macOS 核心几何特性的 $n=5$ 超椭圆（Squircle）连续曲率算法，使任务高亮选中底圆润饱满、零硬折痕；
  - 恢复经典马卡龙·婴儿蓝（`#A2D2FF`，alpha 240）高辨识度柔和配色，取消生硬描边，达到最纯正的 macOS HUD 视觉质感。
- **外面板圆角半径优化**：
  - 外部主面板统一规范为标准 16px 圆角，与内部各项图标、选中胶囊以及 Windows 11 / macOS 窗口曲率形成统一和谐的视觉比例。

---

## [v1.15] - 2026-10-15

### 🎉 SwitchTask v1.15 — macOS 美学精修与系统级性能重构

- **macOS 设计语言与现代排版重构**：
  - **排版字体现代化**：标题默认字体序列升级为 Win11 现代排版字体（优先选用 `Segoe UI Variable Display`，回退至 `Segoe UI` / `Microsoft YaHei UI`），默认字重设定为 500 Medium，彻底告别粗笨大字，获得极致细腻的 macOS 级排版质感；
  - **底部标题绝对居中**：底部窗口标题栏改为横向绝对居中排版（保持水平中心恒定，中段智能省略），彻底消除此前因切换不同长短任务标题而导致的底部文字横向跳动；
  - **原生像素 1:1 清晰呈现**：图标绘制统一遵循 macOS 原生比例像素对齐，杜绝非整数倍插值带来的发虚模糊。
- **系统底层性能优化与无感知响应**：
  - **消除 50ms 轮询定时器**：彻底移除任务栏滚轮检测模块（TaskbarWheelHooker）中的 50ms 定时轮询，改由系统底层低级鼠标钩子与原生线程消息按需驱动，将常驻 CPU 唤醒与空载资源消耗降为 0；
  - **事件循环无阻塞响应**：移除主消息循环中的 `Sleep(10)`，完全依托 Qt 现代事件分发机制驱动，降低系统唤醒延迟；
  - **任务枚举与列表批量提交**：窗口枚举构建阶段引入 `setUpdatesEnabled(false/true)` 批量提交机制，消除加载过程中的中间帧重绘抖动，呼出切换面板瞬间响应更快、更轻盈；
  - **后台图标异步提取与防护**：工作线程安全提取与主线程解耦，高权限或特殊 UWP 窗口不阻塞 GUI 渲染主线程。

---

## [v1.14] - 2026-10-14

### 🎉 SwitchTask v1.14 — 面板定宽修正

- **弹窗宽度不再随“呼出时的前台窗口”变化**：面板宽度由「图标行宽」与「本组全部任务标题的最大宽度（上限 560）」取大，呼出时一次定宽——同一组任务在任意前台状态下呼出宽度完全一致（此前按“初始选中项”定宽，同一组 2 个任务实测 208↔433 逻辑px 不一致）；
- 说明：呼出期间宽度恒定（原行为）；布局、间距、圆角、配色、动效均不变。

---

## [v1.13] - 2026-10-14

### 🎉 SwitchTask v1.13 — 深色 HUD 并轨

- **深色外观并入同一 HUD 深度**：深色模式下弹窗面板由近黑（约 14）调整为与浅色一致的 HUD 深度（约 64）——深色环境下层次清晰（依 macOS「常暗 HUD + 层次对比」：面板比环境亮一阶）；描边同步统一；
- 说明：浅色模式观感、布局、间距、圆角、动效均不变。

---

## [v1.12] - 2026-10-14

### 🎉 SwitchTask v1.12 — HUD 背景再调优

- **深色 HUD 背景再淡一点点**：背景基色 58 → 68（叠底渲染约 54 → 64）——在 macOS 深色 HUD 观感带内更轻盈一档；
- 说明：白字、受光缘、描边、选中蓝、布局与深色主题均不变。

---

## [v1.11] - 2026-10-14

### 🎉 SwitchTask v1.11 — 深色 HUD 背景

- **弹窗背景改为 macOS 式深色 HUD**：背景由浅灰加深为常暗深色面板（深底 + 浅色文字 + 受光缘 + 细描边）——与 macOS 切换器 HUD 一致；前景对比更强；
- **选中底调为更浅的马卡龙·婴儿蓝**（#A2D2FF）：深底上更柔和醒目；
- 说明：布局、间距、圆角、放大动效与深色主题均不变。

---

## [v1.10] - 2026-10-14

### 🎉 SwitchTask v1.10 — 选中态引入马卡龙配色

- **选中态引入马卡龙配色**：选中底改为「加深马卡龙蓝」（#84BFFF）——色相与明度双重对比，选中的是哪个图标一眼可辨；仍为方圆角、无描环的现代语言；
- 说明：布局、背景材质、圆角、间距与字体全部不变；深色模式使用同一品牌蓝。

---

## [v1.9] - 2026-10-14

### 🎉 SwitchTask v1.9 — 选中状态更醒目

- **选中状态更醒目**：① 中性选中底加深一档（浅色模式不透明度 10% → 20%）；② 选中图标的放大比例由 15% 调整为 8%——选中底“环”更宽、轮廓更清晰；
- 说明：上一版中性化后选中底与背景对比偏弱、不易辨认所选图标；本次在保持 macOS 式中性语言的前提下显著增强可辨识度；
- 说明：布局、半透明材质、圆角、字体等全部不变。

---

## [v1.8] - 2026-10-14

### 🎉 SwitchTask v1.8 — 背景材质细化

- **弹窗背景材质细化（参考 macOS 材质）**：在原有半透明背景上增加三层质感——顶部提亮→底部轻沉的柔和光影渐变、约 1 设备像素粒度的细腻颗粒（兼防色带）、顶部内侧的细受光缘（玻璃受光感）；
- 说明：三层质感均为应用自身绘制，任何环境下呈现一致；半透明、圆角、选中底与布局均保持不变。

---

## [v1.7] - 2026-10-14

### 🎉 SwitchTask v1.7 — 弹窗细节精修（macOS 风）

- **弹窗细节精修（参考 macOS）**：选中底改为中性半透明方圆角底、去除白描环（选中提示交给放大动效与底部标题）；面板圆角 8 → 12，观感更圆润；
- **底部留白收窄**：标题文字到面板底边的距离由 32px 收窄到 26px（视觉平衡；顶部留白与图标-文字距离不变）；
- 说明：深色模式与其余样式不受影响；字重等字体配置不变。

---

## [v1.6] - 2026-10-14

### 🎉 SwitchTask v1.6 — 弹窗通透感恢复

- **浅色弹窗恢复通透感**：弹窗背景调回半透明并偏暗一档（柔和灰白）——真机上叠加窗口模糊呈毛玻璃观感；深色态维持原样；
- **材质实现说明**：试验的亚克力染色经实测在远程桌面/虚拟机等合成环境下会被系统渲染为纯色实心层、反而盖死通透感，故采用「半透明填充 + 磨砂模糊」的可靠组合——无论环境是否支持模糊，通透观感都在。

---

## [v1.5] - 2026-10-14

### 🎉 SwitchTask v1.5 — 更新提醒体验完善

- **气泡可交互时长延长至 ~30 秒**（系统上限，原 10 秒）：实测系统只在气泡超时前派发点击——超时后即使气泡仍在屏幕上，点击仅解散气泡、不会传回应用（旧式通知的系统约束）；本次将可交互窗口拉至上限；
- **新增托盘图标单击兜底**：收到更新提醒后，若错过气泡（超时/被关/未来得及点），**单击托盘图标同样进入更新对话框**——提醒存续期间任何时刻都有入口。

---

## [v1.4] - 2026-10-14

### 🎉 SwitchTask v1.4 — 更新提醒点击修复

- **修复「更新提醒」点击有效性**：此前仅在通知弹出后约 12 秒内点击才会打开更新对话框，之后点击会静默失效；现在通知存续期间任意时刻点击均可进入更新对话框（被后续通知取代的提醒除外）；其它通知的点击不改变行为；
- 其余功能与 v1.3 一致：启动自动检查更新 + 每 24 小时复查 + 新版本托盘提醒（点击提醒进入更新对话框）。

---

## [v1.3] - 2026-10-14

### 🎉 SwitchTask v1.3 — 自动更新提醒

- **启动自动检查更新**：启动后约 10 秒静默检查一次；发现新版本时弹出托盘通知「Update Available — SwitchTask vX.Y is available — click to review.」；
- **每 24 小时复查**：长期不重启也会在一天内收到新版本提醒（同一版本每会话只提醒一次，不反复打扰）；
- **一点即达**：点击通知气泡直接打开更新对话框；下载与安装仍需用户点击 Update 确认（不做静默替换）；
- 检查失败静默不打扰；仅只读 GitHub API 一次请求，不产生额外流量。

---

## [v1.2] - 2026-10-14

### 🎉 SwitchTask v1.2 — 滚轮更顺滑 · 自启更可靠 · 宽屏适配

- **任务栏滚轮（Beta）背压**：已有未处理事件时不再排队——快速连滚或系统繁忙时**停手即停**，不再出现过后的连续切换；正常滚动速率下行为不变；
- **开机自启感知「任务管理器禁用」**：被任务管理器/设置禁用后，应用内正确显示为已关闭；重新开启时自动清除系统禁用标记（此前会出现「界面显示已开启、登录却不启动」且无法从应用内恢复）；关闭时一并清理标记；
- **面板宽度宽屏适配**：窗口极多时面板宽度夹取到屏幕可用区（超出部分截断并记录日志），标题加宽后的面板位置也不再越出屏幕——任意窗口数都保证整行可见。

---

## [v1.1] - 2026-10-14

### 🎉 SwitchTask v1.1 — 自动更新链完整 + 代码打磨

- **更新对话框**：写入失败路径恢复控件（原进度条永转、按钮永灰）；版本比较归一化（消除两段/三段版本号的数学边界误报）；下载失败分支清理半成品；**目标版本快照**（下载期间重查更新不再影响重启自证参数）；资产选择优先精确匹配 `SwitchTask.zip`；
- **交互与热路径**：图标缓存改受控容量（LRU ≤128 条，防病态增长）；点击屏蔽容差改为系统双击矩形（高分屏更精准）；滚轮命中判定统一视口坐标；任务栏合成点击**注入前复核光标**；
- **稳定性**：`GetClassName` / `pid` 初始化防御；图标预取共享状态改泄漏式单例（进程退出无静态析构竞争）；钩子日志类别化（`QT_LOGGING_RULES` 可精准静音，默认输出不变）；
- **文档与元数据**：README 增补「下载与安装」、`Ctrl`+`Alt`+`Tab`；配置回退路径修正为 `%APPDATA%`；可执行文件属性填充版权行。

---

## [v1.0] - 2026-10-13

### 🎉 SwitchTask v1.0 — 首个正式版

- macOS 风格的 Windows 独立窗口切换器全新发布；
- 列表中的每个窗口独立一项、按最近使用排序、即选即切；
- 支持 `Alt`+`Tab` 键鼠混合快速切换与松开后常驻点击切换；
- 支持同应用窗口内快捷轮换（`Alt`+`` ` ``）；
- 鼠标悬停即时选中与中键/`Ctrl+W` 关闭窗口；
- 窗口背景毛玻璃特效与 Windows 11 原生圆角完美适配；
- 支持 Per-Monitor V2 高 DPI 自适应（4K/8K 细腻渲染）；
- 支持多显示器智能跟随；
- 内置应用内一键安全更新机制。
