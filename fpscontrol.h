#pragma once
#include <chrono>
#include <thread>
#include <cstdint>
#include <stdexcept>

/**
 * @class FPS
 * @brief 指定したFPSでゲームループを動かすためのクラス
 */
class FPS {
public:
    FPS() = delete;

    /**
     * @brief FPSを指定して初期化
     * @param fps 目標FPS
     */
    explicit FPS(uint64_t fps)
        : m_MicrosecondsPerFrame(1000000 / fps)
    {
        if (fps == 0) {
            throw std::invalid_argument("fps must not be zero");
        }

        auto now = std::chrono::steady_clock::now();

        m_targetTime = now;
        m_prevFrameStartTime = now;
    }

    /**
     * @brief フレーム開始時に呼ぶ
     * @return 前フレーム開始から今回フレーム開始までの経過時間 マイクロ秒
     */
    uint64_t BeginFrame() {
        auto now = std::chrono::steady_clock::now();

        auto delta_us =
            std::chrono::duration_cast<std::chrono::microseconds>(
                now - m_prevFrameStartTime
            ).count();

        m_prevFrameStartTime = now;

        // このフレームを終える目標時刻 = 前回の目標時刻 + 1 フレーム。
        // 「今 + 1 フレーム」にすると、sleep の寝過ごし（Windows では約 1ms）が毎フレームたまって
        // 60 を指定しても 56〜57 FPS になってしまう。前回の目標から数えれば、寝過ごしは次のフレームで取り返せる
        m_targetTime += std::chrono::microseconds(m_MicrosecondsPerFrame);

        // 1 フレーム以上遅れているとき（重い処理・ブレークポイントなど）は今から数え直す。
        // 遅れを取り返そうと、待たずに何フレームも続けて走るのを防ぐ
        if (now > m_targetTime) {
            m_targetTime = now + std::chrono::microseconds(m_MicrosecondsPerFrame);
        }

        return static_cast<uint64_t>(delta_us);
    }

    /**
     * @brief フレーム終了時に呼ぶ
     *
     * 処理が早く終わった場合、目標FPSになるまで待機する。
     */
    void EndFrame() const {
        std::this_thread::sleep_until(m_targetTime);
    }

private:
    uint64_t m_MicrosecondsPerFrame = 0;

    std::chrono::steady_clock::time_point m_targetTime;			// このフレームを終える目標時刻
    std::chrono::steady_clock::time_point m_prevFrameStartTime;
};