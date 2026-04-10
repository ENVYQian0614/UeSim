# UeSim 操作文档

`UeSim` 是基于 Unreal Engine 5.6 的 Go2 仿真采集项目。

当前版本已经支持：

- Go2 四向相机采集
- 手动开始/停止录制
- 任务分段标注
- `task_info.csv` 导出
- 屏幕录制 HUD
- 录制前通过快捷键切换 FPS 和分辨率
- Left / Right 摄像头实时预览窗口（可独立切换分辨率或关闭）

## 1. 环境要求

- Unreal Engine 5.6
- Visual Studio 2022

## 2. 打开项目

1. 右键 `UeSim.uproject`
2. 选择 `Generate Visual Studio project files`
3. 用 Visual Studio 打开生成的解决方案
4. 选择 `Development Editor | Win64`
5. 编译后打开 `UeSim.uproject`

## 3. 运行后的界面说明

进入游戏后，屏幕上会显示一层 HUD：

- 左上角：当前 FPS、分辨率、实时坐标
- 右上角：录制状态和录制时长
- 屏幕左侧：Left 摄像头实时预览（默认 160x120）
- 屏幕右侧：Right 摄像头实时预览（默认 160x120）
- 底部：快捷键提示、Video 状态、Task 状态、Split 数量

坐标显示的是相对本次录制起点的偏移量。

## 4. 快捷键

- `J`：开始/停止普通录制
- `K`：开始/停止任务录制
- `L`：在任务录制中标记一个子任务切分点
- `N`：丢弃当前录制并删除本次输出
- `5`：循环切换 FPS，顺序为 `5 / 10 / 15 / 30`
- `6`：循环切换分辨率，顺序为 `320x240 / 640x480 / 1280x720`
- `1`：循环切换 Left 摄像头预览分辨率，顺序为 `160x120 / 320x240 / 640x480 / OFF`
- `2`：循环切换 Right 摄像头预览分辨率，顺序为 `160x120 / 320x240 / 640x480 / OFF`

说明：

- `5` 和 `6` 只能在未录制时使用
- `J` 录制中不能切到 `K`
- `K` 录制中不能切到 `J`
- `L` 只在 `K` 模式下生效
- `1` 和 `2` 任何时候都可以使用，两个预览窗口独立控制
- 预览窗口切换到 `OFF` 时停止渲染，不消耗额外 GPU 资源

## 5. 两种录制模式

### 5.1 普通录制

普通录制用于只采集 episode 数据，不做任务分段标注。

操作流程：

1. 进入场景后，先用 `5` 和 `6` 调整 FPS 与分辨率
2. 按 `J` 开始录制
3. 控制 Go2 在场景中移动
4. 再按一次 `J` 停止录制

普通录制不会生成 `task_info.csv`。

### 5.2 任务录制

任务录制用于采集 episode 数据，并为轨迹添加子任务切分和命名。

操作流程：

1. 进入场景后，先用 `5` 和 `6` 调整 FPS 与分辨率
2. 按 `K` 开始任务录制
3. 每完成一段语义完整的子任务，按一次 `L`
4. 游戏会暂停并弹出命名窗口
5. 给当前各段子任务填写名称，点击 `Confirm`
6. 继续移动并重复 `L` 标记
7. 到达终点后，再按一次 `K`
8. 游戏会再次暂停，弹出最终命名窗口
9. 点击 `Confirm` 后结束录制并保存 `task_info.csv`

说明：

- 每次弹窗都可以修改之前已经填写过的子任务名称
- 弹窗打开时游戏会暂停
- 确认后游戏恢复

## 6. 丢弃录制

如果本次录制不需要保留：

1. 在录制过程中按 `N`
2. 当前录制会立即停止
3. 本次 episode 输出目录会被删除

这个操作同时适用于普通录制和任务录制。

## 7. 输出目录

输出默认写到：

```text
Saved/Go2Raw/scene_description0/episode_xxxxxx/
```

其中：

- `scene_description0` 是当前默认场景描述
- `episode_xxxxxx` 是自动递增的 episode 目录

每个 episode 目录通常包含：

- `rgb/`：四向相机 RGB 图像
- `depth/`：四向相机深度图
- `frames.jsonl`：逐帧元数据
- `events.jsonl`：事件数据
- `episode_meta.json`：episode 级别元数据

任务录制额外包含：

- `task_info.csv`

## 8. task_info.csv 格式

`task_info.csv` 字段如下：

```csv
subtask_index,start_frame,end_frame,name
```

含义：

- `subtask_index`：子任务序号
- `start_frame`：子任务起始帧
- `end_frame`：子任务结束帧
- `name`：子任务名称

其中帧号与 `frames.jsonl` 中的 `frame_index` 对齐。

## 9. 摄像头预览窗口

屏幕左侧和右侧各有一个小窗口，分别显示 Left 和 Right 摄像头的实时画面。

- 预览画面固定显示尺寸为 200x150 像素
- 实际渲染分辨率由 `1` / `2` 键控制，分辨率越高画面越清晰，但 GPU 开销越大
- 切换到 `OFF` 后预览窗口隐藏，对应的 SceneCaptureComponent 停止渲染
- 预览功能与录制功能完全独立，互不影响

### 自定义预览窗口位置

预览窗口的位置在 `Go2RecordingControlSubsystem.cpp` 的 `BuildAndAddPreviewOverlay()` 中定义。

Left 预览窗口的位置由以下代码控制：

```cpp
+ SOverlay::Slot()
.HAlign(HAlign_Left)
.VAlign(VAlign_Center)
.Padding(FMargin(10.0f, 0.0f, 0.0f, 0.0f))
```

Right 预览窗口的位置由以下代码控制：

```cpp
+ SOverlay::Slot()
.HAlign(HAlign_Right)
.VAlign(VAlign_Center)
.Padding(FMargin(0.0f, 0.0f, 10.0f, 0.0f))
```

#### 如何调整垂直位置

`VAlign` 控制垂直对齐基准：

- `VAlign_Top`：贴顶
- `VAlign_Center`：居中
- `VAlign_Bottom`：贴底

`Padding` 的四个参数是 `FMargin(左, 上, 右, 下)`，用于在对齐基准上做偏移。

**示例：把预览窗口放到中间偏上位置**

将 `VAlign_Center` 改为 `VAlign_Top`，然后通过 `Padding` 的第二个参数（上边距）控制距离顶部的像素值。例如屏幕高度 1080，想放在大约 1/3 位置：

```cpp
// Left 预览 — 左侧偏上
+ SOverlay::Slot()
.HAlign(HAlign_Left)
.VAlign(VAlign_Top)
.Padding(FMargin(10.0f, 250.0f, 0.0f, 0.0f))

// Right 预览 — 右侧偏上
+ SOverlay::Slot()
.HAlign(HAlign_Right)
.VAlign(VAlign_Top)
.Padding(FMargin(0.0f, 250.0f, 10.0f, 0.0f))
```

调整 `250.0f` 这个值即可上下移动。值越大越靠下，值越小越靠上。

#### 如何调整显示大小

在同一个文件顶部的匿名命名空间中修改：

```cpp
static constexpr float PreviewDisplayWidth = 200.0f;   // 显示宽度
static constexpr float PreviewDisplayHeight = 150.0f;   // 显示高度
```

## 10. 当前行为说明

- 项目进入游戏后不会自动开始录制
- 录制由快捷键手动控制
- FPS 和分辨率在录制开始后锁定
- HUD 风格和任务命名流程对齐 `ue5demo`
- 录制输出仍然保留 `UeSim` 现有的 Go2 原始数据格式
- Left / Right 预览窗口在进入游戏后自动显示，默认 Low 分辨率

## 11. 建议验证项

每次修改录制逻辑后，建议至少手动验证以下流程：

1. 进入游戏后不自动录制
2. `5` 和 `6` 能切换设置
3. `J` 能正常开始/结束普通录制
4. `K` + `L` + `K` 能完成任务录制并生成 `task_info.csv`
5. `N` 能删除当前录制目录
6. 进入游戏后 Left / Right 预览窗口自动显示
7. `1` 和 `2` 能独立切换预览分辨率
8. 切换到 `OFF` 后预览消失，再按回到 Low
9. 预览窗口不影响录制功能
