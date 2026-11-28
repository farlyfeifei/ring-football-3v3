# 预览工具

在电脑上用同一份 `game.h` 把画面渲成 PNG / GIF，不需要戒指。

```bash
g++ -O1 -I../firmware/Football3v3 render_previews.cpp -o render_previews
# 或更小的单帧工具：
g++ -O1 -I../firmware/Football3v3 host_preview.cpp -o host_preview
```

`render_previews.cpp` 会输出 128×128 的 PPM。仓库里 `docs/images/` 的成品已经按最近邻放大到 512×512，并加上圆形遮罩，模拟 0.85 寸圆屏。

## 测试（v0.6）

都在电脑上编译运行，用的是同一份 `game.h`：

```bash
cd tools/tests
g++ -O2 -std=c++17 -I../../firmware/Football3v3 goal_test.cpp  -o goal_test  && ./goal_test   # 进球判定：无门将 6×200 必须 100%；有门将的扑救率
g++ -O2 -std=c++17 -I../../firmware/Football3v3 input_test.cpp -o input_test && ./input_test  # 单击 / 双击 / 三连短按退出 / 长按，以及回传门将
g++ -O2 -std=c++17 -I../../firmware/Football3v3 match_sim.cpp  -o match_sim  && ./match_sim 100  # 每档 100 场 90 秒模拟
g++ -O2 -std=c++17 -I../../firmware/Football3v3 sound_test.cpp -o sound_test && ./sound_test   # 合成三种音效，打印时长 / 峰值 / 主频，并写 /tmp/snd_*.wav
g++ -O2 -std=c++17 -I../../firmware/Football3v3 sound_events_test.cpp -o sound_events_test && ./sound_events_test   # 开球 / 进球 / 重新开球 / 完场的声音事件
g++ -O2 -std=c++17 -I../../firmware/Football3v3 shot_diag.cpp  -o shot_diag  && ./shot_diag   # 射门去向与模型对比
g++ -O2 -std=c++17 -I../../firmware/Football3v3 keeper_fit_data.cpp -o kfd && ./kfd          # 导出门将层拟合数据到 /tmp/gkfit.csv
```
