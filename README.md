# UeSim 操作文档

`UeSim` 是基于 Unreal Engine 5.6 的 Go2 仿真采集项目。

当前版本已经支持：

- Go2 四向相机采集
- 手动开始/停止录制
- 任务分段标注
- `task_info.csv` 导出
- 屏幕录制 HUD
- 录制前通过快捷键切换 FPS 和分辨率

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
- 底部：快捷键提示、Video 状态、Task 状态、Split 数量

坐标显示的是相对本次录制起点的偏移量。

## 4. 快捷键

- `J`：开始/停止普通录制
- `K`：开始/停止任务录制
- `L`：在任务录制中标记一个子任务切分点
- `N`：丢弃当前录制并删除本次输出
- `5`：循环切换 FPS，顺序为 `5 / 10 / 15 / 30`
- `6`：循环切换分辨率，顺序为 `320x240 / 640x480 / 1280x720`

说明：

- `5` 和 `6` 只能在未录制时使用
- `J` 录制中不能切到 `K`
- `K` 录制中不能切到 `J`
- `L` 只在 `K` 模式下生效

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

## 9. 当前行为说明

- 项目进入游戏后不会自动开始录制
- 录制由快捷键手动控制
- FPS 和分辨率在录制开始后锁定
- HUD 风格和任务命名流程对齐 `ue5demo`
- 录制输出仍然保留 `UeSim` 现有的 Go2 原始数据格式

## 10. 建议验证项

每次修改录制逻辑后，建议至少手动验证以下流程：

1. 进入游戏后不自动录制
2. `5` 和 `6` 能切换设置
3. `J` 能正常开始/结束普通录制
4. `K` + `L` + `K` 能完成任务录制并生成 `task_info.csv`
5. `N` 能删除当前录制目录
