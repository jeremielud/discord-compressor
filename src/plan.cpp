#include "plan.h"
#include "lang.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <cmath>

namespace {

double fraction(const QString &text)
{
    const QStringList parts = text.split(QLatin1Char('/'));
    const double den = parts.size() > 1 ? parts.at(1).toDouble() : 1.0;
    return den > 0 ? parts.at(0).toDouble() / den : 0.0;
}

int even(double v)
{
    return qMax(2, static_cast<int>(std::lround(v / 2.0)) * 2);
}

// Bitrate under which x264 starts to look blocky at this size. Twice the frame rate does not
// need twice the bits, because consecutive frames look more alike.
double comfortableKbps(double width, double height, double fps)
{
    return width * height * 30.0 * std::pow(fps / 30.0, 0.6) * 0.04 / 1000.0;
}

} // namespace

bool MediaInfo::isHdrTransfer(const QString &name)
{
    return name == QLatin1String("smpte2084") || name == QLatin1String("arib-std-b67");
}

QString MediaInfo::parse(const QByteArray &json, MediaInfo &out)
{
    out = MediaInfo();
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    const QJsonObject format = root.value(QStringLiteral("format")).toObject();
    QString videoCodec, audioCodec, pixelFormat;

    const QJsonArray streams = root.value(QStringLiteral("streams")).toArray();
    for (const QJsonValue &value : streams) {
        const QJsonObject s = value.toObject();
        const QString type = s.value(QStringLiteral("codec_type")).toString();
        const int index = s.value(QStringLiteral("index")).toInt();

        if (type == QLatin1String("audio") && out.audioIndex < 0) {
            out.audioIndex = index;
            audioCodec = s.value(QStringLiteral("codec_name")).toString();
        } else if (type == QLatin1String("video") && out.videoIndex < 0) {
            const QJsonObject disposition = s.value(QStringLiteral("disposition")).toObject();
            if (disposition.value(QStringLiteral("attached_pic")).toInt())
                continue;
            out.videoIndex = index;
            videoCodec = s.value(QStringLiteral("codec_name")).toString();
            pixelFormat = s.value(QStringLiteral("pix_fmt")).toString();
            out.width = s.value(QStringLiteral("width")).toInt();
            out.height = s.value(QStringLiteral("height")).toInt();
            out.fps = fraction(s.value(QStringLiteral("avg_frame_rate")).toString());
            const QString transfer = s.value(QStringLiteral("color_transfer")).toString();
            out.hdr = isHdrTransfer(transfer);
            out.maybeHdr = (transfer.isEmpty() || transfer == QLatin1String("unknown"))
                && pixelFormat.contains(QLatin1String("10"));
            const QJsonArray sideData = s.value(QStringLiteral("side_data_list")).toArray();
            for (const QJsonValue &side : sideData) {
                const int rotation = side.toObject().value(QStringLiteral("rotation")).toInt();
                if (std::abs(rotation) % 180 == 90)
                    std::swap(out.width, out.height);
            }
        }
    }

    if (out.videoIndex < 0 || out.width <= 0 || out.height <= 0)
        return L("This file contains no video.", "Ce fichier ne contient pas de vidéo.");

    out.duration = format.value(QStringLiteral("duration")).toString().toDouble();
    if (!(out.duration > 0))
        return L("The video does not state its duration.", "La durée de la vidéo est introuvable.");
    if (!(out.fps > 0))
        out.fps = 30;
    out.size = format.value(QStringLiteral("size")).toString().toLongLong();

    const QString container = format.value(QStringLiteral("format_name")).toString();
    const bool mp4 = container.contains(QLatin1String("mp4"));
    const bool matroska = container.contains(QLatin1String("webm")); // ffprobe cannot tell .mkv from .webm
    out.playable = pixelFormat == QLatin1String("yuv420p")
        && ((mp4 && videoCodec == QLatin1String("h264")
             && (audioCodec.isEmpty() || audioCodec == QLatin1String("aac") || audioCodec == QLatin1String("mp3")))
            || (matroska && (videoCodec == QLatin1String("vp8") || videoCodec == QLatin1String("vp9"))
                && (audioCodec.isEmpty() || audioCodec == QLatin1String("opus") || audioCodec == QLatin1String("vorbis"))));
    return QString();
}

EncodePlan EncodePlan::make(const MediaInfo &info, qint64 maxBytes)
{
    EncodePlan p;
    p.width = even(info.width);
    p.height = even(info.height);
    p.fps = info.fps;
    if (p.fps > 61) {
        p.fps = 60;
        p.fpsReduced = true;
    }

    // MP4 index: about 16 bytes per frame, video and audio (48 audio frames a second).
    const double index = 8192 + info.duration * (p.fps + (info.audioIndex >= 0 ? 48 : 0)) * 16;
    // x264 lands within about 1 % of the requested size over two passes.
    double totalKbps = (maxBytes * 0.985 - index) * 8 / 1000 / info.duration;
    // A source that is already small gains nothing from being inflated.
    if (info.size > 0)
        totalKbps = qMin(totalKbps, 2.0 * info.size * 8 / 1000 / info.duration);

    if (info.audioIndex >= 0) {
        p.audioKbps = totalKbps > 1500 ? 160
                    : totalKbps > 700  ? 128
                    : totalKbps > 350  ? 96
                    : totalKbps > 150  ? 64
                                       : 32;
    }
    p.videoKbps = static_cast<int>(totalKbps - p.audioKbps);
    if (p.videoKbps < 40)
        return p;
    p.possible = true;

    // Largest picture that stays clean at this bitrate. Scaling down looks better than blocks.
    const int shortSide = qMin(info.width, info.height);
    const auto fit = [&](double fps) {
        int chosen = shortSide;
        for (int side : {shortSide, 1440, 1080, 720, 540, 480, 360, 240}) {
            if (side > shortSide)
                continue;
            chosen = side;
            const double k = double(side) / shortSide;
            if (p.videoKbps >= comfortableKbps(info.width * k, info.height * k, fps))
                break;
        }
        return chosen;
    };
    int side = fit(p.fps);
    // Below 720p, sharpness matters more than 60 frames per second.
    if (side < qMin(shortSide, 720) && p.fps > 31) {
        p.fps = p.fps >= 47 ? p.fps / 2 : 30;
        p.fpsReduced = true;
        side = fit(p.fps);
    }
    if (side < shortSide) {
        const double k = double(side) / shortSide;
        p.width = even(info.width * k);
        p.height = even(info.height * k);
        p.resized = true;
    }
    return p;
}

QString EncodePlan::summary() const
{
    return L("%1×%2, %3 fps, %4 kbps", "%1×%2, %3 i/s, %4 kbit/s")
        .arg(width).arg(height).arg(std::lround(fps)).arg(videoKbps);
}
