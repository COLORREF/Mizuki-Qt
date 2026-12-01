//
// Created by TX on 2026/6/19.
//

#include "TypewriterLabel.h"

#include "Core/SizeManager/SizeManager.h"

TypewriterLabel::TypewriterLabel(QWidget *parent) :
    QLabel(parent)
{
    setAlignment(Qt::AlignmentFlag::AlignCenter);
    connect(&_timer, &QTimer::timeout, this, &TypewriterLabel::tick);
    connect(SizeManager::manager(), &SizeManager::sizeAdjustmentCompleted, this, &TypewriterLabel::reSetFontSize);
    setTexts({
        QStringLiteral("特別なことはないけど、君がいると十分です"),
        QStringLiteral("今でもあなたは私の光"),
        QStringLiteral("君ってさ、知らないうちに私の毎日になってたよ"),
        QStringLiteral("君と話すと、なんか毎日がちょっと楽しくなるんだ"),
        QStringLiteral("今日はなんでもない日。でも、ちょっとだけいい日"),
    });
    setSpeed(100, 50, 2000);
}

void TypewriterLabel::setTexts(const QStringList &texts)
{
    _timer.stop();
    _texts = texts;
    _textIdx = 0;
    _charIdx = 0;
    _state = State::Type;
    setText(QString());
}

void TypewriterLabel::setSpeed(const int typeMs, const int deleteMs, const int pauseMs)
{
    _typeMs = typeMs;
    _deleteMs = deleteMs;
    _pauseMs = pauseMs;
}

void TypewriterLabel::start()
{
    if (_texts.isEmpty())
        return;
    _timer.start(_typeMs);
}

void TypewriterLabel::stop()
{
    _timer.stop();
}

void TypewriterLabel::skip()
{
    if (_texts.isEmpty())
        return;
    _textIdx = (_textIdx + 1) % _texts.size();
    _charIdx = 0;
    _state = State::Type;
    _timer.start(_typeMs);
    setText(QString());
}

// ─────────────────────────────────────────────
// 状态机核心：Type → Pause → Delete → Type ...
// ─────────────────────────────────────────────
void TypewriterLabel::tick()
{
    if (_texts.isEmpty())
    {
        _timer.stop();
        return;
    }

    const QString &cur = _texts[_textIdx];

    switch (_state)
    {
        case State::Type :
            if (_charIdx < cur.size())
            {
                ++_charIdx;
                setText(cur.left(_charIdx));
                _timer.start(_typeMs);
            }
            else
            {
                // 打字完成 → 暂停（仅多条文本时进入删除循环）
                if (_texts.size() > 1)
                {
                    _state = State::Pause;
                    _timer.start(_pauseMs);
                }
                // 单条文本：保持显示，不删除
            }
            break;

        case State::Pause :
            _state = State::Delete;
            _timer.start(_deleteMs);
            break;

        case State::Delete :
            if (_charIdx > 0)
            {
                --_charIdx;
                setText(cur.left(_charIdx));
                _timer.start(_deleteMs);
            }
            else
            {
                // 删除完成 → 下一条
                _state = State::Type;
                _textIdx = (_textIdx + 1) % _texts.size();
                _timer.start(_typeMs);
            }
            break;
    }
}

void TypewriterLabel::reSetFontSize()
{
    const int vw = qRound(window()->width() / window()->devicePixelRatio());
    const double s = vw > 1280 ? qBound(0.85, vw / 2000.0, 1.0) : 1.0;
    const int subPx = vw >= 1280 ? qRound(30.0 * s) : vw >= 768 ? qRound(24.0 * s) : vw >= 480 ? 16 : 14;
    
    QFont f1 = font();
    f1.setPixelSize(subPx);
    setFont(f1);
}
