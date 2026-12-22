#pragma once

#include "signalformat.h"

#include <QDateTime>
#include <QSize>
#include <QString>
#include <QVector>

namespace bars {

struct CardTemplate;

// Values available to {tokens} in text layers.
struct TokenContext {
    const CardTemplate *tpl = nullptr;
    QString outputName;
    QSize size;          // actual render size
    SignalFormat fmt;    // actual output signal
    QDateTime now;
};

struct TokenInfo {
    QString token;
    QString description;
};

QString expandTokens(const QString &text, const TokenContext &ctx);
bool hasAnimatedTokens(const QString &text);
QVector<TokenInfo> availableTokens();

// Time-of-day timecode. 29.97/59.94 use drop-frame counting (separator ';').
QString timeOfDayTimecode(const QDateTime &now, int fpsNum, int fpsDen);

} // namespace bars
