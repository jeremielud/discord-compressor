#pragma once

#include <QByteArray>
#include <QString>

// What ffprobe says about the source.
struct MediaInfo
{
    double duration = 0;  // seconds
    qint64 size = 0;      // bytes
    int videoIndex = -1;  // ffmpeg stream index, cover art excluded
    int audioIndex = -1;  // -1: no sound
    int width = 0;        // as displayed, rotation applied
    int height = 0;
    double fps = 0;
    bool hdr = false;
    bool maybeHdr = false; // more than 8 bits, and the file does not say
    bool playable = false; // already in a format Discord plays in the chat

    static bool isHdrTransfer(const QString &name);
    // Returns an empty string on success, otherwise a message for the user.
    static QString parse(const QByteArray &ffprobeJson, MediaInfo &out);
};

// How to encode it so that it fits.
struct EncodePlan
{
    bool possible = false;
    int videoKbps = 0;
    int audioKbps = 0;
    int width = 0;
    int height = 0;
    double fps = 0;
    bool resized = false;
    bool fpsReduced = false;

    static EncodePlan make(const MediaInfo &info, qint64 maxBytes);
    QString summary() const;
};
