#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <d3d11.h>
#include <wrl/client.h>
#include "../system/commontypes.h"
#include "../system/Camera.h"
#include "../system/C3DShape.h"
#include "SplineCamera.h"
#include "MoveCameraTrack.h"

// カメラワーク（スプラインカメラ）の編集ツール一式。モーション編集シーンが持つ。
//   ・スプラインの編集 UI（再生設定・曲線エディター・速度・ロール）
//   ・ライブラリ（キャラ / 技 / テイク）への保存・読み込み・削除
//   ・3D 画面で制御点・注視点をクリックして選び、軸ギズモをドラッグして動かす
//   ・スプライン視点の映像を別窓に出すプレビュー
// 経路は「基準位置（P1 の足元）からの相対座標」で保存するので、対戦画面でも同じ画が撮れる
class CameraWorkEditor
{
public:
	// center：既定の経路で囲む中心（注視点）。2人のまん中あたりを渡す
	void Init(const Vector3& center);

	// 再生中ならスプラインを進めて、スプライン視点のカメラを動かす
	void Update(float dt);

	// 左クリックで制御点・注視点を選び、ギズモの軸をドラッグして動かす。
	// viewCam は今メイン画面を描いているカメラ（マウスのレイを作るのに使う）
	void UpdatePicking(const Camera& viewCam);
	void ClearSelection();

	// 経路の可視化と、選んでいる点のギズモ（3D 描画の中で呼ぶ）
	void DrawInScene();

	// UI（Begin/End は呼ばない。呼び出し側の窓の中に描く）
	void DrawSplineUI();
	void DrawLibraryUI(const Vector3& origin, const std::string& p1Model, const std::string& p2Model);

	// プレビュー窓：drawScene でシーンを描いてもらい、スプライン視点でオフスクリーンに撮る
	void RenderPreview(const std::function<void()>& drawScene);
	void DrawPreviewWindow();
	bool previewOpen = false;

	// ---- 技のカメラ（技の F に合わせてカメラを決める）----
	// テイクをライブラリから読み込んで、編集中の経路にする（ライブラリ欄の名前もそろえる）
	bool LoadTake(const std::string& character, const std::string& move, const std::string& take, std::string* error = nullptr);
	// 今の経路がどのテイクか（"キャラ/技/テイク"）。LoadTake・ライブラリの保存/読み込みで変わる。空なら未保存の経路
	const std::string& LoadedTakeKey() const { return m_loadedKey; }
	// 技の moveFrame F 目のカメラを決める（Update の代わりに毎 F 呼ぶ）。
	// moveEnd は技の最後の F、fightPos / fightLook は戻り先の対戦カメラの画
	CamSample UpdateForMove(const MoveCamera& cam, int moveFrame, int moveEnd,
	                        const Vector3& fightPos, const Vector3& fightLook);

	Camera&       SplineView() { return m_view; }	// スプライン視点のカメラ
	SplineCamera& Spline()     { return m_spline; }

private:
	SplineCamera m_spline;
	Camera       m_view;		// スプラインが動かすカメラ

	// ---- フレーム（技と合わせるための F 単位の確認）----
	bool m_scrub      = false;	// F を指定して見る（ON の間は再生しない）
	int  m_scrubFrame = 0;		// 見ている F（0 始まり）
	void drawFrameUI();

	// ---- ライブラリ ----
	char m_libChar[128] = "kiyo";	// 日本語は UTF-8 で1文字3バイトなので余裕を取る
	char m_libMove[128] = "";
	char m_libTake[128] = "take1";
	std::vector<std::string> m_libChars;	// 一覧のキャッシュ（選択が変わった時とボタンで更新）
	std::vector<std::string> m_libMoves;
	std::vector<std::string> m_libTakes;
	std::string m_libStatus;				// 直前の操作結果
	std::string m_loadedKey;				// 今の経路がどのテイクか（"キャラ/技/テイク"）
	void refreshLibraryLists();

	// ---- ギズモ ----
	enum class GizmoAxis { None, X, Y, Z };
	enum class PickKind  { None, ControlPoint, Lookat };
	PickKind  m_selectedKind  = PickKind::None;
	int       m_selectedIndex = -1;
	GizmoAxis m_dragAxis      = GizmoAxis::None;
	std::unique_ptr<Cylinder> m_gizmoShaft;
	std::unique_ptr<Cone>     m_gizmoHead;
	float m_gizmoShaftLen   = 60.0f;
	float m_gizmoShaftRad   = 3.0f;
	float m_gizmoHeadLen    = 20.0f;
	float m_gizmoHeadRad    = 8.0f;
	float m_gizmoPickThresh = 8.0f;		// 軸ドラッグの当たり判定しきい値（ワールド単位）

	bool     computeMouseRay(const Camera& cam, Vector3& outOrigin, Vector3& outDir) const;
	Vector3* getPickTarget(PickKind kind, int index);
	void     drawGizmo();

	// ---- プレビュー（オフスクリーン）----
	UINT m_rtW = 0, m_rtH = 0;
	Microsoft::WRL::ComPtr<ID3D11Texture2D>          m_colorTex;
	Microsoft::WRL::ComPtr<ID3D11RenderTargetView>   m_rtv;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_srv;
	Microsoft::WRL::ComPtr<ID3D11Texture2D>          m_depthTex;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView>   m_dsv;
	void createPreviewTarget();
};
