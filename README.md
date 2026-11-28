# 指环足球 3v3

在 [STACK ANYWAY AI 指环](https://stack-anyway.com/)（ESP32-S3，128×128 圆形屏）上运行的像素风 3 对 3 足球游戏。

红队由你用戒指上的 BOOT 键操控，蓝队是 AI。赛前先选难度、再选一项技能；比赛中对着戒指麦克风吹气即可发动技能。

<p align="center">
  <img src="docs/images/gameplay.gif" width="256" alt="模拟对局演示">
</p>

<p align="center">
  <img src="docs/images/pitch.png" width="192" alt="比赛画面">
  <img src="docs/images/kickoff.png" width="192" alt="开球">
  <img src="docs/images/goal.png" width="192" alt="进球">
  <img src="docs/images/fulltime.png" width="192" alt="完场">
</p>

## 画面

开球时红队在中圈持球，比分在顶部，剩余时间在底部。一场 90 秒，进球庆祝期间计时暂停。

| 开球 | 进球 | 完场 |
| --- | --- | --- |
| ![kickoff](docs/images/kickoff.png) | ![goal](docs/images/goal.png) | ![fulltime](docs/images/fulltime.png) |

开球瞬间会短暂显示当前难度：

<p align="center">
  <img src="docs/images/kickoff_label.png" width="192" alt="开球时的难度标签">
</p>

## 操作

每局开始前先进入两个菜单：**单击**循环选项，**长按 0.5 秒**确认。完场后按一下按键回到难度选择。

| 情境 | 单击 | 长按 0.5 秒 |
| --- | --- | --- |
| 菜单（难度 / 技能） | 下一项 | 确认 |
| 进攻（红队持球） | 传给队友 | 立即射门 |
| 防守或球在地上 | 切换被控制的红队外场球员（白点跟着走） | 按住期间，该球员去追持球人或球；松开后恢复 AI |

按键是 GPIO0（BOOT），25 ms 消抖。开机后要先松开按键，才开始接受输入。长按到达 0.5 秒时立刻触发，松开不会再当成单击。

当前被控制的红队球员头顶有一个白色小像素。

抢到球后，丢球的人不会被瞬移推开，而是踉跄约 0.6 秒（速度降到约 30%），慢慢走回防守位置；新持球人有 0.8 秒抢断免疫，并会向前冲一小段，自然拉开距离。

<p align="center">
  <img src="docs/images/stagger.png" width="192" alt="抢断后的踉跄">
</p>

## 技能

每场最多发动 **3 次**（比分下方三个小黄点表示剩余次数）。对着戒指上的麦克风**吹气**发动。时机不对（例如该射门时蓝队却拿着球）会浪费一次，屏幕上短暂显示 `MISS`。三次用完后再吹，会短暂显示 `NO SKILL`，不影响比赛。

<p align="center">
  <img src="docs/images/no_skill.png" width="192" alt="技能已用完">
</p>

赛前在技能菜单里选一项。界面下方有麦克风电平条，吹到越过白色刻度线会显示 `BLOW!`，可以先在这里试气。

<p align="center">
  <img src="docs/images/blow.png" width="192" alt="吹气测试">
</p>

| 技能 | 发动时机 | 效果 |
| --- | --- | --- |
| **大力射门** Power Shot | 红队持球 | 立刻射门。系统抽 70% 判定进球：进则高速穿网；不进则打在门柱外侧的墙上，比赛继续。 |
| **强力抢断** Power Steal | 蓝队持球 | 当前控制的红队球员（或默认外场球员）高速冲向持球人并立刻抢下球权。丢球方同样是踉跄回防，没有瞬移。 |
| **门神战吼** Keeper Roar | 红队持球 | 蓝队两名外场球员立刻退到本方两个角旗区，停留约 3 秒（或直到蓝队重新拿到球）。蓝队守门员仍守在门前。 |

<p align="center">
  <img src="docs/images/skill_power_shot.png" width="160" alt="大力射门">
  <img src="docs/images/skill_power_steal.png" width="160" alt="强力抢断">
  <img src="docs/images/skill_keeper_roar.png" width="160" alt="门神战吼">
</p>

门神战吼发动后，蓝队会被赶到角旗区，给红队留出带球空间：

<p align="center">
  <img src="docs/images/roar_effect.png" width="192" alt="门神战吼效果">
</p>

如果麦克风初始化失败，游戏仍可正常玩，只是技能不可用，技能菜单上会提示 `NO MIC - SKILLS OFF`。

## 难度

三档都建立在最初那版「新手」参数上，再整体提高 50%。系数会乘到蓝队跑动、逼抢反应、守门员和传球/射门精度上。蓝队外场速度不会超过红队按住逼抢时的冲刺（0.9 像素/帧）。

<p align="center">
  <img src="docs/images/level_rookie.png" width="160" alt="新手">
  <img src="docs/images/level_pro.png" width="160" alt="职业">
  <img src="docs/images/level_legend.png" width="160" alt="传奇">
</p>

下面是电脑上同一套脚本的模拟结果（每档 20 场、每场 90 秒；红队防守时按住逼抢，进攻时传球或射门）：

| 难度 | 倍率 | 比分（红 : 蓝 / 90 秒） | 红队持球 | 平均每次持球 | 蓝队传球 / 分钟 | 蓝队射门 / 90 秒 | 蓝队进球 / 90 秒 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 新手 Rookie | ×1.5 | 1.10 : 0.25 | 56% | 1.37 秒 | 16.8 | 7.9 | 0.25 |
| 职业 Pro | ×1.8 | 0.70 : 1.20 | 57% | 1.30 秒 | 15.3 | 14.2 | 1.20 |
| 传奇 Legend | ×2.16 | 0.65 : 3.55 | 54% | 1.23 秒 | 15.2 | 20.9 | 3.55 |

## AI 设计

蓝队（以及红队无人控制的队友）使用分层的足球 AI，而不是乱跑：

- **球队状态**：持球时进攻，丢球时防守。
- **球员状态**：追球、带球、出球、支援进攻、回防落位。
- **支援点**：在持球人身前采样一小块网格，按传球是否安全、距离是否合适、距离对方球门远近、周围空间打分，支援的队友跑向最高分的点。
- **阵型回家点**：每名外场球员有自己的落位，随球和攻防状态前后移动。
- 蓝队持球后会立刻向红队球门带球；靠近球门或射门线路干净就射；红队逼近且队友有空档就传球，可以一脚出球。门将拿到球后很快传给空档队友。

这些是按公开资料重新实现的思路，**没有复制**第三方源码：

- 球员/球队状态和支援点打分，参考 Mat Buckland《Programming Game AI by Example》第 4 章 Simple Soccer（[说明页](http://www.ai-junkie.com/books/toc_pgaibe.html)）。原书配套代码没有明确的开源许可，相关移植也有 GPL 版本，因此只借鉴设计。
- 阵型回家点受到 [HELIOS Base](https://github.com/helios-base/helios-base)（MIT）的启发。
- 带球 / 短传 / 射门的动作划分，对照过 [Google Research Football](https://github.com/google-research/football)（Apache-2.0）。

`firmware/Football3v3/game.h` 里有对应的注释。本仓库中我们自己写的代码以 MIT 许可发布（见 [LICENSE](LICENSE)）。

## 硬件引脚

板子是斑梨 Spotpear ESP32-S3-LCD-0.85-AI / STACK ANYWAY AI 指环。屏幕按官方教程做了额外的初始化（含最终 `MADCTL` = `0x08`）。

| 功能 | 引脚 |
| --- | --- |
| 屏幕 RST / MOSI / SCLK / CS / DC / 背光 | GPIO 38 / 39 / 40 / 41 / 42 / 14 |
| BOOT 按键 | GPIO 0（内部上拉，按下为低） |
| ES8311 I2C SDA / SCL | GPIO 11 / 10 |
| I2S MCLK / BCLK / LRCK | GPIO 8 / 4 / 6 |
| I2S 麦克风数据（ASDOUT→ESP） | GPIO 5 |
| I2S DAC 输入（未播声音） | GPIO 7 |
| 功放使能 PA_CTRL | GPIO 3（保持关闭） |

屏幕：GC9A01 兼容，128×128，偏移 (2, 1)，颜色反转打开，SPI 20 MHz。

## 吹气检测与调参

麦克风在后台任务里按 16 kHz 采集。吹气是持续的低频高能量噪声，判定方式是：约 20 ms 一窗的 RMS，再看低频能量占比。

可调常量在 `firmware/Football3v3/Football3v3.ino` 顶部：

| 常量 | 默认值 | 含义 |
| --- | --- | --- |
| `BLOW_K` | 3.5 | RMS 要超过噪声底的倍数 |
| `BLOW_ABS_MIN` | 300 | RMS 的绝对下限（int16 单位） |
| `BLOW_LF_RATIO` | 0.55 | 约 300 Hz 以下能量占比下限（吹气偏闷，说话偏亮） |
| `BLOW_HOLD_MS` | 250 | 要持续这么久才触发 |
| `BLOW_COOLDOWN_MS` | 1500 | 触发后的冷却 |
| `BLOW_MUTE_BTN_MS` | 300 | 按键前后忽略麦克风，减少误触 |

串口 115200 会大约每 0.25 秒打印一行 `MIC rms=… floor=… thr=… lf=…`。吹动时打印 `BLOW!`。如果吹不动，把 `BLOW_ABS_MIN` 降到 150 左右；如果说话也会触发，提高 `BLOW_LF_RATIO` 或 `BLOW_K`。

## 编译与烧录

需要 [arduino-cli](https://arduino.github.io/arduino-cli/)、esp32 核心 3.3.4、以及 [Arduino_GFX](https://github.com/moononournation/Arduino_GFX) 库。分区表用仓库里的 `partitions.csv`（16 MB 闪存，和原厂戒指布局一致）。

```bash
cd firmware/Football3v3
arduino-cli compile \
  --fqbn esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,FlashMode=dio,PSRAM=opi,PartitionScheme=custom,USBMode=hwcdc \
  --build-path build-out --output-dir out .
```

烧录请用合并后的 16 MB 镜像从地址 0 整片写入（Windows 上戒指一般在 COM7）：

```bash
python -m esptool --chip esp32s3 --port COM7 --baud 460800 write-flash 0x0 out/Football3v3.ino.merged.bin
```

**不要把 16 MB 的 `.bin` 提交进 git。** 完整镜像挂在 [Releases](https://github.com/farlyfeifei/ring-football-3v3/releases) 里，可直接下载烧录。

这会覆盖戒指上当前的固件（包括平台里刷进去的应用和官方主界面）。原厂完整备份如果还在，可以用下面的方式整片刷回：

```bash
python -m esptool --chip esp32s3 --port COM7 --baud 460800 write-flash 0x0 ring-backup-full.bin
```

## 项目结构

```
firmware/Football3v3/   固件源码（Arduino 工程）
  Football3v3.ino       屏幕、按键、ES8311 / I2S 吹气检测
  game.h                比赛逻辑、AI、菜单与绘制
  partitions.csv        16 MB 分区表
tools/                  电脑上渲染预览图 / GIF 的小工具
docs/images/            README 用的圆屏截图（512×512）和演示 GIF
LICENSE                 MIT
```

## 许可

本仓库中我们原创的固件、工具和文档以 MIT 许可发布。第三方项目只借鉴了公开的设计思路，没有复制其源码；各自的许可见上文「AI 设计」一节。
