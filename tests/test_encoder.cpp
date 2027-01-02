#include "encoder.h"

#include <QtTest>

// Encodes short generated videos with the real ffmpeg.
class TestEncoder : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;

    QString make(const QString &name, const QStringList &args)
    {
        const QString path = m_dir.filePath(name);
        QProcess p;
        p.setProcessChannelMode(QProcess::ForwardedErrorChannel);
        p.start("ffmpeg", QStringList{"-v", "error", "-y"} + args + QStringList{path});
        return p.waitForFinished(60000) && p.exitCode() == 0 ? path : QString();
    }
    static QStringList noise(const QString &size, int seconds)
    {
        return {"-f", "lavfi", "-i", QString("testsrc2=s=%1:r=30:d=%2,noise=alls=40:allf=t").arg(size).arg(seconds)};
    }
    static QString probe(const QString &path, const QString &entries)
    {
        QProcess p;
        p.start("ffprobe", {"-v", "error", "-show_entries", entries, "-of", "default=nw=1", path});
        p.waitForFinished();
        return QString::fromUtf8(p.readAllStandardOutput()).remove('\r');
    }
    struct Result { Encoder::Outcome outcome; QString path, message; };
    static Result encode(const QString &input, qint64 limit)
    {
        Encoder e;
        QSignalSpy spy(&e, &Encoder::finished);
        e.start(input, limit);
        if (spy.isEmpty() && !spy.wait(120000))
            return {Encoder::Failed, {}, "timeout"};
        return {spy[0][0].value<Encoder::Outcome>(), spy[0][1].toString(), spy[0][2].toString()};
    }
    QStringList leftovers() const { return QDir(m_dir.path()).entryList({"*.part", "*.log*", "*.mbtree"}, QDir::Files | QDir::Hidden); }

private slots:
    void fitsAndPlays()
    {
        const QString in = make("clip é 'x'.mkv", noise("640x360", 6) + QStringList{"-f", "lavfi", "-i", "sine=d=6",
            "-metadata", "location=+48.85+002.35/", "-pix_fmt", "yuv420p10le", "-c:v", "libx264", "-preset", "ultrafast", "-qp", "18", "-c:a", "aac"});
        QVERIFY(!in.isEmpty());
        const Result r = encode(in, 1'000'000);
        QVERIFY2(r.outcome == Encoder::Done, qPrintable(r.message));
        const qint64 size = QFileInfo(r.path).size();
        QVERIFY2(size <= 1'000'000 && size > 850'000, qPrintable(QString::number(size)));
        const QString info = probe(r.path, "stream=codec_name,pix_fmt:format_tags");
        QVERIFY2(info.contains("h264") && info.contains("aac") && info.contains("pix_fmt=yuv420p\n"), qPrintable(info));
        QVERIFY(!info.contains("48.85"));
        QVERIFY(leftovers().isEmpty());

        // A second run must not overwrite the first result.
        const Result again = encode(in, 1'000'000);
        QCOMPARE(again.outcome, Encoder::Done);
        QVERIFY(again.path != r.path);
        // And the result itself needs no work.
        QCOMPARE(encode(r.path, 1'000'000).outcome, Encoder::AlreadyFits);
    }
    void oddSizeWithoutSound()
    {
        const QString in = make("odd.mkv", noise("321x241", 2) + QStringList{"-pix_fmt", "yuv444p", "-c:v", "libx264", "-qp", "10"});
        const Result r = encode(in, 300'000);
        QVERIFY2(r.outcome == Encoder::Done, qPrintable(r.message));
        QVERIFY(QFileInfo(r.path).size() <= 300'000);
    }
    void hdr()
    {
        QProcess list;
        list.start("ffmpeg", {"-hide_banner", "-encoders"});
        list.waitForFinished();
        if (!list.readAllStandardOutput().contains("libx265"))
            QSKIP("no x265 to make an HDR source");
        const QString in = make("hdr.mkv", noise("320x180", 2) + QStringList{"-pix_fmt", "yuv420p10le", "-c:v", "libx265", "-x265-params",
            "log-level=none:colorprim=bt2020:transfer=smpte2084:colormatrix=bt2020nc", "-crf", "10",
            "-color_primaries", "bt2020", "-color_trc", "smpte2084", "-colorspace", "bt2020nc"});
        QVERIFY(!in.isEmpty());
        const Result r = encode(in, 300'000);
        QVERIFY2(r.outcome == Encoder::Done, qPrintable(r.message));
        list.start("ffmpeg", {"-hide_banner", "-filters"});
        list.waitForFinished();
        const bool zscale = list.readAllStandardOutput().contains(" zscale ");
        list.start("ffmpeg", {"-hide_banner", "-h", "filter=scale"});
        list.waitForFinished();
        if (!zscale && !list.readAllStandardOutput().contains(" out_transfer "))
            QSKIP("this ffmpeg cannot convert HDR");
        QVERIFY(!probe(r.path, "stream=color_transfer").contains("smpte2084"));
    }
    void cancelLeavesNothing()
    {
        const QString in = make("long.mkv", noise("1280x720", 8) + QStringList{"-c:v", "libx264", "-preset", "ultrafast", "-qp", "18"});
        Encoder e;
        QSignalSpy spy(&e, &Encoder::finished);
        QSignalSpy progress(&e, &Encoder::progress);
        e.start(in, 3'000'000);
        // Past 25 %, the second pass is writing the output.
        QTRY_VERIFY_WITH_TIMEOUT(!progress.isEmpty() && progress.last()[0].toInt() > 26, 60000);
        e.cancel();
        QCOMPARE(spy.size(), 1);
        QCOMPARE(spy[0][0].value<Encoder::Outcome>(), Encoder::Cancelled);
        QVERIFY(!e.isRunning());
        QVERIFY(leftovers().isEmpty());
        QVERIFY(!QFile::exists(m_dir.filePath("long_discord.mp4")));
    }
    void notAVideo()
    {
        QFile f(m_dir.filePath("text.mp4"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("hello");
        f.close();
        const Result r = encode(f.fileName(), 1'000'000);
        QCOMPARE(r.outcome, Encoder::Failed);
        QVERIFY(!r.message.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestEncoder)
#include "test_encoder.moc"
