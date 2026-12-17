# 40000 Chips: Qt Widgets と Qt Quick

Qt の Widgets の例「40000 Chips」と、それを Qt Quick に移植したものです。
4 万個のチップを 4 つのビューで表示し、拡大縮小、回転、スクロール、選択、ドラッグができます。

- `chip_widgets/`: Qt 6.12.1 に付いている例（`examples/widgets/graphicsview/chip`）。qmake の `chip.pro` を外しただけで、ほかは変えていません
- `chip_quick/`: Qt Quick への移植。The Qt Company の [qt-widgets-to-quick スキル](https://github.com/TheQtCompanyRnD/agent-skills/tree/main/skills/qt-widgets-to-quick)を読み込んだ Claude Code（モデルは Claude Opus 5.5）が書きました。人が変えたのは、ファイルの先頭の著作権表示だけです

移植は Widgets を使いません。
画面は QML（Qt Quick Controls）、チップの描画は `QCanvasPainterItem` です。

## 必要なもの

- Qt 6.12 以降（Qt Quick、Qt Quick Controls）
- Qt CanvasPainter（Qt のアドオン。Qt 6.12.1 のパッケージ名は `qt.qt6.6121.addons.qtcanvaspainter`）。移植だけが使います
- CMake、Ninja、C++ コンパイラ
- 移植の描画には GPU が要ります。`QT_QPA_PLATFORM=offscreen` などのソフトウェアの描画では、チップが描かれません

## ビルドと起動

```sh
cmake -S chip_quick -B build/chip_quick -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=$HOME/Qt/6.12.1/gcc_64
cmake --build build/chip_quick
./build/chip_quick/chip
```

Qt CanvasPainter を Qt とは別の場所に置いた場合は、その場所を `-DQT_ADDITIONAL_PACKAGES_PREFIX_PATH=<場所>` で渡します。
元の Widgets 版は `chip_widgets` を同じようにビルドします。

## 元と違うところ

- 印刷は、PDF ファイルへの書き出しになりました。中身はビューの画像で、元のようなベクターではありません
- Graphics View にあたるものが Qt Quick に無いので、スクロール、拡大の中心、ラバーバンドでの選択、当たり判定を `ChipView` と `ChipScene` に書いています。元と同じ動きにするため、Qt の Graphics View の実装に合わせています
- アンチエイリアスありの線が、元より少し濃く出ます

## 比べるためのハーネス

`-DCHIP_BENCH=ON` を付けてビルドすると、移植にハーネスが入ります。
元の側は `chip_quick/bench/widgets` を別にビルドします（元のソースをそのまま使い、`main.cpp` だけをハーネスに替えます）。

```sh
cmake -S chip_quick -B build/chip_quick_bench -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=$HOME/Qt/6.12.1/gcc_64 -DCHIP_BENCH=ON
cmake --build build/chip_quick_bench
cmake -S chip_quick/bench/widgets -B build/chip_widgets_harness -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=$HOME/Qt/6.12.1/gcc_64
cmake --build build/chip_widgets_harness
```

どちらも、環境変数 `CHIP_HARNESS` を設定して起動すると、決まった操作をアプリの中から送り、終わると終了します。

| 環境変数 | 意味 |
|---|---|
| `CHIP_HARNESS` | `bench`（操作ごとの時間を測る）か `shots`（場面ごとに画面を撮る） |
| `CHIP_HARNESS_OUT` | 結果（`widgets.csv` か `quick.csv`、画像）を書くフォルダ |
| `CHIP_HARNESS_TAG` | 結果の各行に付ける名前（何回目か、など） |
| `CHIP_HARNESS_VIEWPORT` | 左上のビューの大きさ `幅x高さ`。既定は `560x360` |
| `CHIP_HARNESS_WINDOW` | 最初に表示する前のウィンドウの大きさ `幅x高さ` |
| `CHIP_HARNESS_COLOR_SCHEME` | `light` か `dark` |

時間は、操作のイベントを 1 つ送ってから、それを映したフレームが出るまでです。
移植の側は、ハーネスが動くときだけ垂直同期を切ります。

## ライセンス

ファイルの先頭に、それぞれのライセンスを SPDX の形で書いています。
ライセンスの全文は `LICENSES/` にあります。

| ファイル | ライセンス | 理由 |
|---|---|---|
| `chip_widgets/` | LicenseRef-Qt-Commercial OR BSD-3-Clause | Qt の例のまま |
| `chip_quick/chipview.*`、`chip_quick/chipscene.*` | (LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only) AND BSD-3-Clause | Qt の Graphics View、QAbstractScrollArea、QAbstractSlider の実装（LGPL/GPL）と、例のコードを含むため |
| `chip_quick/TickedSlider.qml` | LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only | ホイールの扱いが QAbstractSlider の実装に沿っているため |
| `chip_quick/` のほかのファイル、画像 | BSD-3-Clause | 例のコードを含むものは The Qt Company の著作権表示を残しています |
