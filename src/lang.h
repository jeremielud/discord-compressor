#pragma once

#include <QLocale>
#include <QString>

// Two languages, chosen from the system locale: no translation files, no extra build tools.
inline QString L(const char *en, const char *fr)
{
    static const bool french = QLocale().language() == QLocale::French;
    return QString::fromUtf8(french ? fr : en);
}

// Decimal megabytes: whichever way Discord counts, the file is never too big.
inline QString megabytes(qint64 bytes)
{
    return QLocale().toString(bytes / 1e6, 'f', 1) + L(" MB", " Mo");
}
