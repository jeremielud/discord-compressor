#include "plan.h"

#include <QtTest>

static MediaInfo video(int w, int h, double fps, double seconds, bool sound = true)
{
    MediaInfo i;
    i.width = w;
    i.height = h;
    i.fps = fps;
    i.duration = seconds;
    i.videoIndex = 0;
    i.audioIndex = sound ? 1 : -1;
    return i;
}

class TestPlan : public QObject
{
    Q_OBJECT

private slots:
    void staysWithinBudget()
    {
        for (double seconds : {3.0, 30.0, 300.0, 1800.0}) {
            const EncodePlan p = EncodePlan::make(video(1920, 1080, 60, seconds), 20'000'000);
            QVERIFY(p.possible);
            QVERIFY((p.videoKbps + p.audioKbps) * 125.0 * seconds < 20'000'000);
        }
    }
    void keepsSizeWhenThereIsRoom()
    {
        const EncodePlan p = EncodePlan::make(video(1920, 1080, 60, 20), 20'000'000);
        QVERIFY(!p.resized && !p.fpsReduced);
        QCOMPARE(p.width, 1920);
    }
    void scalesDownLongVideos()
    {
        const EncodePlan p = EncodePlan::make(video(1920, 1080, 60, 600), 20'000'000);
        QVERIFY(p.resized && p.fpsReduced);
        QVERIFY(p.height < 720);
        QCOMPARE(p.fps, 30.0);
    }
    void keepsPortraitAndEvenSizes()
    {
        const EncodePlan p = EncodePlan::make(video(1081, 1919, 30, 200), 20'000'000);
        QVERIFY(p.height > p.width);
        QCOMPARE(p.width % 2, 0);
        QCOMPARE(p.height % 2, 0);
    }
    void silentVideoGetsAllTheBits()
    {
        const EncodePlan p = EncodePlan::make(video(1280, 720, 30, 60, false), 20'000'000);
        QCOMPARE(p.audioKbps, 0);
        QVERIFY(p.videoKbps > EncodePlan::make(video(1280, 720, 30, 60), 20'000'000).videoKbps);
    }
    void refusesTheImpossible()
    {
        QVERIFY(!EncodePlan::make(video(1920, 1080, 30, 4 * 3600), 20'000'000).possible);
    }
    void readsRotationHdrAndCoverArt()
    {
        MediaInfo i;
        const QString error = MediaInfo::parse(R"({"streams":[
            {"index":0,"codec_type":"video","codec_name":"mjpeg","width":500,"height":500,"disposition":{"attached_pic":1}},
            {"index":1,"codec_type":"audio","codec_name":"aac"},
            {"index":2,"codec_type":"video","codec_name":"hevc","pix_fmt":"yuv420p10le","width":3840,"height":2160,
             "avg_frame_rate":"30000/1001","color_transfer":"arib-std-b67","side_data_list":[{"rotation":-90}]}],
            "format":{"format_name":"mov,mp4,m4a","duration":"12.5","size":"1000"}})", i);
        QCOMPARE(error, QString());
        QCOMPARE(i.videoIndex, 2);
        QCOMPARE(i.audioIndex, 1);
        QCOMPARE(i.width, 2160);
        QCOMPARE(i.height, 3840);
        QVERIFY(i.hdr && !i.playable);
    }
    void rejectsSoundOnly()
    {
        MediaInfo i;
        QVERIFY(!MediaInfo::parse(R"({"streams":[{"index":0,"codec_type":"audio"}],"format":{"duration":"3"}})", i).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestPlan)
#include "test_plan.moc"
