#pragma once

// ロード画面。シーンを初めて開くとき（init の間）に出す。
//
// init はゲームループの外で一気に走る（終わるまで描画も入力も止まる）。
// そこで init の区切りごとに Progress を呼んでもらい、その場で 1 枚描いて画面に出す（Present）。
//   ・SceneManager が、新しいシーンの init の前後で Begin / End を呼ぶ
//   ・シーンの init は、重い処理の区切りで Progress(0〜1) を呼ぶ（ロード画面を出していないときは何もしない）
//
// 画像は assets/texture/loading/ の 3 枚（元の画像 loading_original.png から作ったもの）
//   loading_bg.png    … 文字もバーも消した背景（1672 × 941）
//   loading_panel.png … 「LOADING...」の文字と空のバー。端はなめらかに透明（1136 × 261）
//   loading_fill.png  … バーの中身（赤い縞）を、斜めを戻してまっすぐにした帯（1011 × 27）
// パネルは右下に置く（位置と大きさは LoadingScreen.cpp の kPanelScale / kBarRightMargin / kBarBottomMargin）。
// 中身は、伸ばした長さだけ切り出して（UV）、斜めに傾けて（せん断行列）描く。両端が元の画像と同じ斜めになる
class LoadingScreen
{
public:
	static void Begin();				// 画像を読み込み（初回だけ）、0% で 1 回描く
	static void Progress(float rate);	// 0〜1。バーを伸ばして描き直す
	static void End();					// 100% を描いて終わる

	static bool IsActive() { return s_active; }

private:
	static void draw();					// 背景とバーを描いて画面に出す
	static void pumpMessages();			// 止まっている間も、ウィンドウが「応答なし」にならないようメッセージを処理する

	static inline bool  s_active = false;
	static inline float s_rate   = 0.0f;	// 今のバーの長さ（0〜1）
};
