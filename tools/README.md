# 预览工具

在电脑上用同一份 `game.h` 把画面渲成 PNG / GIF，不需要戒指。

```bash
g++ -O1 -I../firmware/Football3v3 render_previews.cpp -o render_previews
# 或更小的单帧工具：
g++ -O1 -I../firmware/Football3v3 host_preview.cpp -o host_preview
```

`render_previews.cpp` 会输出 128×128 的 PPM。仓库里 `docs/images/` 的成品已经按最近邻放大到 512×512，并加上圆形遮罩，模拟 0.85 寸圆屏。
