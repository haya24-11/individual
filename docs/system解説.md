# system フォルダ解説（2026-12-07 時点）

`system/` にある .h / .cpp を、役割・依存関係・このプロジェクトでの使われ方の3つでまとめた資料。
（`stb_image.h` と `imgui/` は外部ライブラリなので中身の解説は省く）

## 0. 使われ方の記号

| 記号 | 意味 |
|---|---|
| ◎ 直接 | プロジェクト側（ルートの .cpp と `scene/`）から直接呼んでいる |
| ○ 間接 | プロジェクト側は呼ばないが、◎ のファイルが内部で使っている（消すと壊れる） |
| △ 一部 | ファイルは使っているが、中の関数・クラスの大半は使っていない |
| × 未使用 | ビルドはされる（vcxproj に入っている）が、どこからも呼ばれていない |
| － 対象外 | vcxproj に入っていない（ビルドされない） |

調べ方：`#include` の関係と、クラス名・関数名をプロジェクト全体で grep した結果。
`system/` のファイルは `fpscontrol.h` と `imgui_backup_nondocking/` を除いて全部 vcxproj に入っている。

---

## 1. 全体の依存関係（層）

下の層ほど土台。矢印は「使っている」向き。

```mermaid
graph TD
  subgraph 外部ライブラリ
    DX[DirectX11 / DirectXTK SimpleMath]
    AS[Assimp]
    STB[stb_image / stb_perlin]
    IG[ImGui]
    DI[DirectInput8]
    DW[Direct2D / DirectWrite]
  end

  subgraph 基盤
    CT[commontypes.h] --> DX
    NC[noncopyable.h]
    TR[transform.h] --> CT
  end

  subgraph 描画の土台
    RE[renderer] --> CT & NC
    DH[dx11helper]
    SH[CShader] --> DH & RE
    TX[CTexture] --> STB
    MT[CMaterial] --> RE & DH
    VB[CVertexBuffer] --> RE & DH
    IB[CIndexBuffer] --> RE & DH
  end

  subgraph メッシュ
    ME[CMesh] --> RE
    MR[CMeshRenderer] --> VB & IB & ME
    MM[meshmanager] --> ME & MR & SH
    AP[AssimpPerse] --> AS & TX & TN[CTreeNode]
    SM[CStaticMesh] --> ME & AP & TX
    SMR[CStaticMeshRenderer] --> SM & MR & MT
  end

  subgraph アニメーション
    AD[CAnimationData] --> AS
    BC[BoneCombMatrix] --> RE
    AM[CAnimationMesh] --> SM & SMR & AP & BC & TR
    AB[CAnimationMeshBlender] --> AM
    AO[CAnimationObject ×] --> AB
  end

  subgraph デバッグ用の形
    SHP[C3DShape] --> DR[各 Drawer] --> SHM[各形状メッシュ CBoxMesh など] --> ME
    DR --> MR & MT & SH
  end

  subgraph 2D
    SP[CSprite] --> TX & MT & SH & VB & IB
    LS[LoadingScreen] --> SP
  end

  subgraph シーン
    IS[IScene]
    SF[SceneClassFactory] --> IS
    SC[scenemanager] --> SF & LS & DU[DebugUI]
    DU --> IG
  end

  subgraph その他
    CO[collision] --> TR & SHP & PL[CPlane.h]
    CA[camera] --> RE & POL[CPolar3D ×]
    UT[utility] --> AS
    INP[CDirectInput] --> DI
  end
```

注意：`camera.h`・`renderer.cpp`・`DebugUI.h`・`LoadingScreen.cpp` は `../Application.h`（system の外）を include している。
system が上の層（アプリ本体）に依存しているので、system だけを別のプロジェクトに持っていくと Application も要る。

---

## 2. ファイルごとの解説

### 2.1 基盤（型・共通の部品）

| ファイル | 何をするか | 依存 | 使われ方 |
|---|---|---|---|
| `commontypes.h` | `Vector2/3/4`・`Matrix4x4`・`Quaternion`・`Color`（DirectXTK SimpleMath の別名）、`ComPtr`、`PI` を定義する。ほぼ全ファイルの土台 | DirectXMath, SimpleMath | ◎ Character, scene のほぼ全部 |
| `noncopyable.h` | コピー禁止の基底クラス `NonCopyable`。継承するとコピーできなくなる | なし | ○ Renderer, CShader, CTexture など |
| `transform.h` | `SRT`（拡大・回転（オイラー角）・位置・ピボット → 行列）と、クォータニオンを足した `SRTQ` | commontypes | ○ C3DShape の Draw(SRT)、アニメの姿勢計算（SRTQ） |
| `CTreeNode.h` | 子を `unique_ptr` で持つ汎用の木構造テンプレート | なし | ○ AssimpPerse・CAnimationMesh がボーンの親子関係に使う |

### 2.2 描画の土台（DirectX11）

| ファイル | 何をするか | 依存 | 使われ方 |
|---|---|---|---|
| `renderer.h/.cpp` | DirectX11 のデバイス・スワップチェーン・深度バッファ・定数バッファ（World/View/Projection/Material/Light/RimLight）・ブレンドステートをまとめて持つ static クラス `Renderer`。`Begin/End`（画面クリアと Present）、行列やライトの設定、深度・カリング・塗りつぶし方法の切り替え。頂点 `VERTEX_3D`、`MATERIAL`、`BONE`、`LIGHT`、`RIMLIGHT`、`SUBSET` 構造体もここ | commontypes, noncopyable, d3d11, Application.h | ◎ game.cpp（Init/Begin/End）、Character（SetWorldMatrix）、各シーン |
| `dx11helper.h/.cpp` | シェーダーのコンパイル、定数バッファ・頂点バッファ・インデックスバッファ・StructuredBuffer・SRV・UAV の作成、頂点/ピクセル/ジオメトリシェーダーの作成を行う関数群 | d3dcompiler, d3d11 | ◎ DepthOfField（ポストエフェクトのシェーダーとバッファ）／○ CShader, CMaterial, バッファ類 |
| `CShader.h/.cpp` | 頂点・ピクセル・（任意で）ジオメトリシェーダーと頂点レイアウトを作り、`SetGPU` でセットする | dx11helper, renderer | ◎ 各シーンで "Shader3D"（通常）と "Skin3D"（スキンメッシュ）を作って ShaderManager に登録。Character は "Skin3D" を使う |
| `CTexture.h/.cpp` | 画像ファイル（またはメモリ上の画像）を stb_image で読んで SRV を作る。`SetGPU` で t0 にセット | stb_image, renderer | ○ CSprite, CStaticMesh（モデルのテクスチャ）, AssimpPerse |
| `CMaterial.h` | `MATERIAL`（環境光・拡散・鏡面・発光・光沢・テクスチャ有無）の定数バッファ（スロット 3）を持つクラス。上の方に古い定義がコメントで残っている | dx11helper, renderer | ○ CSprite, CStaticMeshRenderer, 各 Drawer |
| `CVertexBuffer.h` | 頂点バッファのテンプレート。作成・セット・`Modify`（書き換え） | dx11helper, renderer | ○ CMeshRenderer, CSprite, TriangleDrawer |
| `CIndexBuffer.h` | インデックスバッファ（32bit）。作成・セット | dx11helper, renderer | ○ CMeshRenderer, CSprite, TriangleDrawer |
| `stb.cpp` / `stb_image.h` | stb_image の実体を作る（`STB_IMAGE_IMPLEMENTATION`）。PNG・JPG などを読む外部ライブラリ | なし | ○ CTexture |

### 2.3 メッシュ（モデル）とリソース管理

| ファイル | 何をするか | 依存 | 使われ方 |
|---|---|---|---|
| `CMesh.h` | 頂点（`VERTEX_3D`）とインデックスの配列を持つ、メッシュの基底クラス | renderer | ○ すべてのメッシュの親 |
| `CMeshRenderer.h` | CMesh から頂点・インデックスバッファを作って描く。サブセット単位の描画（`DrawSubset`）もある | CVertexBuffer, CIndexBuffer, CMesh | ○ CStaticMeshRenderer と各 Drawer の親 |
| `meshmanager.h/.cpp` | `ResourceManager<T>`：文字列キーで `unique_ptr` を登録・取得する static な入れ物。`ShaderManager`（= `ResourceManager<CShader>`）と `MeshManager`（メッシュとレンダラーを登録）を用意する。.cpp はほぼ空 | CMesh, CMeshRenderer, CShader | ◎ ShaderManager は Character と全シーン、MeshManager は FightScene（ステージなどの静的モデル） |
| `AssimpPerse.h/.cpp` | Assimp でモデル（FBX など）を読み、頂点・インデックス・サブセット・マテリアル・テクスチャ・ボーン辞書・ボーンの親子の木を取り出す（名前空間 `GM31::GE::myAssimp`） | Assimp, CTexture, CTreeNode, utility | ○ CStaticMesh, CAnimationMesh |
| `CStaticMesh.h/.cpp` | 動かないモデル。AssimpPerse で読み込んで、マテリアル・サブセット・テクスチャを持つ | CMesh, AssimpPerse, CTexture | ◎ FightScene（モデル選択・ステージ）／○ CAnimationMesh の親 |
| `CStaticMeshRenderer.h/.cpp` | CStaticMesh をサブセットごとにマテリアルとテクスチャを切り替えて描く | CStaticMesh, CMeshRenderer, CMaterial | ◎ FightScene／○ CAnimationMesh の中で使う |

### 2.4 アニメーション（スキンメッシュ）

| ファイル | 何をするか | 依存 | 使われ方 |
|---|---|---|---|
| `CAnimationData.h/.cpp` | アニメーションだけの FBX を名前付きで読み込んで持つ（Assimp の Importer ごと保持）。`GetAnimation(name)` で `aiAnimation*` を返す | Assimp | ◎ MotionLibrary（モーション一覧とキャッシュ）、FightScene, MotionScene |
| `BoneCombMatrix.h/.cpp` | ボーン行列（最大 400 本）の定数バッファ。`Update` で書き込み、`SetGPU` でシェーダーへ渡す | renderer, dx11helper | ◎ Character（`m_bones`）、FightScene, MotionScene |
| `CAnimationMesh.h/.cpp` | 骨入りモデル。キー番号を指定して各ボーンの姿勢を計算し（`Update`）、ボーン行列を作って描く。ルートの XZ を固定する（`SetLockRootXZ`）、腰の XZ を返す（`GetRootXZ`＝ルートモーション用）、ボーンのワールド位置・行列を返す（`GetBonePosition` など＝判定用）、姿勢の上乗せ（`SetPoseOffsets`＝MotionScene の姿勢編集）もここ | CStaticMesh, CStaticMeshRenderer, AssimpPerse, CAnimationData, BoneCombMatrix, transform, utility | ○ CAnimationMeshBlender の親 |
| `CAnimationMeshBlender.h/.cpp` | CAnimationMesh に、2つのアニメーションを混ぜる機能を足したもの。`UpdateCrossFade(from, fromKey, to, toKey, rate)` で切り替え時のブレンドを行う。古い時間ベースのブレンド（`SetFromAnimation` / `SetToAnimation` / `UpdateBlended`）も残っている | CAnimationMesh, transform | ◎ Character（`m_mesh`）、FightScene, MotionScene ／ △ `UpdateBlended` 系は未使用 |
| `CAnimationObject.h/.cpp` | Blender とボーン行列を持って、時間で再生するだけの簡易オブジェクト | BoneCombMatrix, CAnimationMeshBlender | × 未使用（Character が役割を置き換えている） |

### 2.5 デバッグ用の形（線・箱・球など）

2層になっている。`C3DShape`（クラスで扱う）→ 各 `○○Drawer`（関数で描く。メッシュを1つだけ作って使い回す）→ 各 `C○○Mesh`（頂点を作る）。

| ファイル | 何をするか | 依存 | 使われ方 |
|---|---|---|---|
| `C3DShape.h/.cpp` | `Sphere`・`Cone`・`Box`・`Cylinder`・`Segment`・`Capsule` のクラス。共通の `Draw(SRT/行列, 色)`・`SetSize`。最初の1個を作ったときに全 Drawer を初期化する | 各 Drawer, transform | ◎ `Box`（FightScene の判定表示・MotionScene）、`Segment`（座標軸・CameraWorkEditor）、`Sphere`（SplineCamera の制御点）、`Cone`・`Cylinder`（CameraWorkEditor のギズモ）／ △ `Capsule` は未使用 |
| `BoxDrawer.h/.cpp` | 箱を描く | CBoxMesh, CMeshRenderer, CMaterial, CShader | ○ Box |
| `SphereDrawer.h/.cpp` | 球を描く。地面に落ちる影を描く関数もある | CSphereMesh ほか | ○ Sphere, Capsule |
| `CylinderDrawer.h/.cpp` | 円柱を描く | CCylinderMesh ほか | ○ Cylinder, Capsule |
| `ConeDrawer.h/.cpp` | 円錐を描く（回転行列つきの版もある） | CConeMesh ほか | ○ Cone |
| `CapsuleDrawer.h/.cpp` | 円柱＋球2つでカプセルを描く | SphereDrawer, CylinderDrawer | ○ 初期化だけ呼ばれる。描画は未使用（`Capsule` クラスも CapsuleDrawer を使わず、CylinderDrawer と SphereDrawer を直接呼んでいる） |
| `LineDrawer.h/.cpp` | 線を描く。`SetLineWidth` で太さ | CLineMesh ほか | ◎ FightScene, MotionScene, SplineCamera（曲線の表示）／○ Segment |
| `TriangleDrawer.h/.cpp` | 三角形1枚を描く | CVertexBuffer, CIndexBuffer, CMaterial, CShader | × 未使用（初期化もされていない） |
| `CBoxMesh.h` / `CSphereMesh.h` / `CConeMesh.h/.cpp` / `CCylinderMesh.h/.cpp` / `CLineMesh.h/.cpp` | 各形の頂点とインデックスを作る（CMesh の子） | CMesh | ○ 各 Drawer |
| `AimOrientation.h` | ある向き（ベクトル）を向くクォータニオンを作り、円錐と球で向きを見える化する | utility, ConeDrawer, SphereDrawer | × 未使用 |

### 2.6 2D（板ポリ・文字・ロード画面）

| ファイル | 何をするか | 依存 | 使われ方 |
|---|---|---|---|
| `CSprite.h/.cpp` | テクスチャを貼った四角形（板ポリ）。3D 空間にも 2D にも置ける。UV とマテリアル（色・透明度）を後から変えられる | CTexture, CMaterial, CShader, CVertexBuffer, CIndexBuffer | ◎ FightScene（床・奥の壁・左右の壁）、MotionScene、TitleScene（タイトル画面）／○ LoadingScreen |
| `LoadingScreen.h/.cpp` | シーンを初めて開くとき（init の間）に出すロード画面。init の途中で `Progress(0〜1)` を呼ぶとバーが伸びる。止まっている間もウィンドウが「応答なし」にならないようメッセージを処理する | CSprite, renderer, Application.h | ◎ scenemanager（Begin/End）、各シーンの init（Progress） |
| `DirectWrite.h/.cpp` | Direct2D / DirectWrite で文字を描く。フォントファイルの読み込み、影つき、一部だけ色やフォントを変える描画など | Direct2D, DirectWrite, commontypes | × 未使用（文字は今 ImGui で出している） |

### 2.7 シーンとデバッグ UI

| ファイル | 何をするか | 依存 | 使われ方 |
|---|---|---|---|
| `IScene.h` | シーンの基底インターフェース（`init` / `update` / `draw` / `dispose`） | なし | ◎ TitleScene, FightScene, MotionScene が継承 |
| `SceneClassFactory.h` | クラス名の文字列からシーンを作るファクトリ。`REGISTER_CLASS(クラス名)` を書くと起動時に自動で登録される | IScene | ◎ 3つのシーンの .h の最後で `REGISTER_CLASS` |
| `scenemanager.h/.cpp` | 今のシーンを持って Update / Draw を呼ぶ。`RequestScene` で切り替えを予約し、次の Update の頭で切り替える。一度作ったシーンは消さずに残す（戻ったら続きから）。初めて作るときはロード画面を出す | SceneClassFactory, LoadingScreen, DebugUI | ◎ game.cpp、各シーン（シーン移動） |
| `DebugUI.h/.cpp` | ImGui の初期化と描画。シーンが登録した関数を毎フレーム呼んでウィンドウを描く。今のシーンが登録した関数だけを描く（`SetActiveOwner`） | ImGui, renderer, Application.h | ◎ game.cpp、各シーン |
| `imgui/` | ImGui 本体（ドッキング対応版）。外部ライブラリ | DirectX11, Win32 | ◎ ツール画面すべて |
| `imgui_backup_nondocking/` | ドッキング非対応の古い ImGui の控え | － | － 対象外 |

### 2.8 入力・カメラ・数学・当たり判定・その他

| ファイル | 何をするか | 依存 | 使われ方 |
|---|---|---|---|
| `CDirectInput.h` | DirectInput8 のキーボードとマウス（シングルトン）。毎フレーム状態を取り、押している・押した瞬間を返す | DirectInput8 | ◎ game.cpp（毎フレーム取得）、InputBuffer（格ゲー入力）、各シーン、FreeFlyCamera |
| `Inputmanager.h` | CDirectInput の上に、離した瞬間・押している時間などを足した `CInputManager` | CDirectInput | × 未使用（格ゲー入力はルートの InputBuffer が受け持つ） |
| `camera.h/.cpp` | 位置・注視点・上方向からビュー行列と射影行列（視野角 45°、near 1、far 10000、左手系）を作り、Renderer にセットする基本カメラ | renderer, CPolar3D, Application.h | ◎ FightScene・MotionScene・TitleScene が `Camera` を持ち、FightingCamera・FreeFlyCamera・SplineCamera は `Camera&` を受け取って位置と注視点を動かす（継承はしていない） |
| `CPolar3D.h` | 極座標（半径・仰角・方位角）→ XYZ の変換。クラス名は `CPolor3D`（綴りが違う） | commontypes | × 未使用（camera.h が include しているだけ） |
| `collision.h/.cpp` | 当たり判定の関数群（名前空間 `GM31::GE::Collision`）。球・AABB・OBB・カプセル・円柱どうし、球と AABB/OBB/円柱、点と線・線分の距離、線分どうし・直線どうしの最短距離、直線と平面の交差、三角形の内側判定、AABB の座標変換など | transform, C3DShape（Cylinder）, CPlane.h | △ 使っているのは `BoundingBoxAABB` / `CollisionAABB`（押し合い判定）と、`Line` / `Segment` / `ClosestDistanceBetweenLines` / `calcPointLineDist`（CameraWorkEditor でマウスで点や軸をつかむ）だけ |
| `CPlane.h/.cpp` | 3点から平面の方程式を作る `CPlane`。`Plane` 構造体 | commontypes | ○ `Plane` 構造体だけ collision が使う／× `CPlane` クラスは未使用 |
| `utility.h/.cpp` | 文字コード変換（UTF-8・ワイド・マルチバイト）、`fs::path` → UTF-8、Assimp の行列 → DirectX の行列、ビルボード行列、向きのクォータニオン、スクリーン座標 → ワールド座標、円錐・円の中のランダムな点 | Assimp, Windows | ◎ `PathToUtf8String` と `utf8_…` を CameraLibrary・MoveData（日本語のファイル名）が使う／○ `aiMtxToDxMtx` を CAnimationMesh が使う |
| `RandomEngine.h` | mt19937_64 を使う乱数クラス。整数・実数・確率・正規分布・重み付き抽選・シャッフル・抜き出し | 標準ライブラリ | × 未使用 |
| `stb_perlin.h` / `stbperlin.cpp` | パーリンノイズ（外部ライブラリ）と、その実体を作る .cpp | なし | × 未使用 |
| `fpscontrol.h` | フレームレート制御の `FPS` クラス | 標準ライブラリ | － 対象外（ルートにある同じ名前の `fpscontrol.h` を game.cpp が使っている） |

---

## 3. 1 フレームの流れ（どこで system が動くか）

```
main.cpp → game.cpp
  初期化  Renderer::Init → CDirectInput::Init → DebugUI::Init → SceneManager::SetCurrentScene("TitleScene")
                                                                   └ SceneClassFactory::create → LoadingScreen → scene.init()
  毎フレーム
    CDirectInput::GetKeyBuffer / GetMouseState     （入力を取る）
    SceneManager::Update  → 予約された切り替え → 今のシーンの update
         FightScene::update → Character::Control / Update
              └ CAnimationMeshBlender::Update / UpdateCrossFade（ボーンの姿勢）
         → 押し合い（Collision::CollisionAABB）など
    Renderer::Begin
    SceneManager::Draw    → 今のシーンの draw
         Camera::Draw（View・Projection） → CSprite（床・壁） → Character::Draw（Skin3D + BoneCombMatrix）
         → C3DShape の Box / Segment（判定・軸の表示）、LineDrawer
    DebugUI::Render（ImGui）
    Renderer::End（Present）
```

---

## 4. 未使用のファイル・機能のまとめ

| 区分 | 対象 |
|---|---|
| ファイルごと未使用 | `AimOrientation.h`、`CAnimationObject.h/.cpp`、`TriangleDrawer.h/.cpp`、`CPolar3D.h`、`DirectWrite.h/.cpp`、`Inputmanager.h`、`RandomEngine.h`、`stb_perlin.h` / `stbperlin.cpp` |
| ビルド対象外 | `fpscontrol.h`（ルートのものを使用）、`imgui_backup_nondocking/` |
| 中の一部だけ未使用 | `Capsule` クラスと `CapsuleDrawer` の描画、`CPlane` クラス、`CAnimationMeshBlender` の `UpdateBlended` 系、`collision` の AABB と直線・線分以外の関数 |

未使用でもビルドは通っているので、今すぐ消す必要はない。
今後使えそうなもの：
- `collision` のカプセル・OBB … 攻撃判定を斜めの形にしたくなったとき
- `RandomEngine` … 演出のゆらぎ、CPU の行動の抽選
- `DirectWrite` … 試合中のダメージ表示・コンボ数など、ImGui ではない本番用の文字
- `SphereDrawerDrawShadow` … キャラの足元の丸い影

---

## 5. 読んでいて気づいた注意点

1. **`collision.cpp` の `calcAABB` のバグ**：`std::vector<Vector3> transformedVertices(vertices.size());` でサイズ分の (0,0,0) を作ったあとに `push_back` しているので、AABB に必ず原点が含まれる。使うときは `reserve` にするか、`push_back` を添字の代入にする。
2. **`Segment` の名前の衝突**：`C3DShape.h` の `Segment`（線分を描くクラス）と `GM31::GE::Collision::Segment`（線分の構造体）が同じ名前。collision を使う .cpp では `namespace Col = GM31::GE::Collision;` のように別名で書く（CameraWorkEditor・FightScene はそうしている）。
3. **`CMeshRenderer::Draw(D3D_PRIMITIVE_TOPOLOGY)` が `m_IndexNum * 2` を描く**：インデックス数の 2 倍を描こうとしている。線（LINELIST）用に書かれたものと思われるが、他の形で使うと範囲外を読む。
4. **同じ名前の構造体が2つある**：`renderer.h` の `BONE` / `MATERIAL` / `SUBSET` / `WEIGHT`（DirectX 用）と、`AssimpPerse.h` の `GM31::GE::myAssimp::BONE` など（Assimp 用）。名前空間で分かれているので衝突はしないが、どちらを使っているか読み間違えやすい。
5. **system が `Application.h` に依存している**：camera・renderer・DebugUI・LoadingScreen が画面サイズや HINSTANCE を Application から取っている。
6. **`SceneClassFactory::create` は、登録されていない名前だと assert で止まる**（Debug ビルド）。`RequestScene` に渡す名前は `REGISTER_CLASS` したクラス名と同じにする。
