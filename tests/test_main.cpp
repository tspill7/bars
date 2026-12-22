// Bars accuracy tests. Checks code values against SMPTE RP 219-2002 (10-bit Y'CbCr tables),
// region geometry, encoding rules, file writers and template round-trips.

#include "canvas.h"
#include "cardtemplate.h"
#include "exporter.h"
#include "pattern.h"
#include "presets.h"
#include "protection.h"
#include "renderer.h"
#include "tokens.h"

#include <algorithm>
#include <cmath>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QRgba64>
#include <QTemporaryDir>
#include <QtEndian>
#include <cstdio>

using namespace bars;

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond, ...)                                                                                     \
    do {                                                                                                     \
        ++g_checks;                                                                                          \
        if (!(cond)) {                                                                                       \
            ++g_failures;                                                                                    \
            std::printf("FAIL %s:%d: %s — ", __FILE__, __LINE__, #cond);                                     \
            std::printf(__VA_ARGS__);                                                                        \
            std::printf("\n");                                                                               \
        }                                                                                                    \
    } while (0)

static SignalFormat fmt10() { return SignalFormat{Colorimetry::BT709, Range::Narrow, 10}; }

static void testEncoding()
{
    const SignalFormat f = fmt10();
    CHECK(f.encode(0.0) == 64, "black %d", f.encode(0.0));
    CHECK(f.encode(1.0) == 940, "white %d", f.encode(1.0));
    CHECK(f.encode(0.75) == 721, "75%% %d", f.encode(0.75));
    CHECK(f.encode(0.40) == 414, "40%% %d", f.encode(0.40));
    CHECK(f.encode(0.15) == 195, "15%% %d", f.encode(0.15));
    CHECK(f.encode(-0.02) == 46, "-2%% %d", f.encode(-0.02));
    CHECK(f.encode(0.02) == 82, "+2%% %d", f.encode(0.02));
    CHECK(f.encode(0.04) == 99, "+4%% %d", f.encode(0.04));
    CHECK(f.encode(-1.0) == 4, "lowest legal code %d", f.encode(-1.0));
    CHECK(f.encode(2.0) == 1019, "highest legal code %d", f.encode(2.0));

    const SignalFormat n8{Colorimetry::BT709, Range::Narrow, 8};
    CHECK(n8.encode(0.75) == 180, "8-bit 75%% %d", n8.encode(0.75));
    CHECK(n8.encode(1.0) == 235 && n8.encode(0.0) == 16, "8-bit narrow endpoints");
    const SignalFormat f8{Colorimetry::BT709, Range::Full, 8};
    CHECK(f8.encode(0.75) == 191, "8-bit full 75%% %d", f8.encode(0.75));
    CHECK(f8.encode(-0.02) == 0 && f8.clips(-0.02), "full range clips sub-black");
    const SignalFormat n12{Colorimetry::BT709, Range::Narrow, 12};
    CHECK(n12.whiteCode() == 3760 && n12.blackCode() == 256, "12-bit narrow");
    const SignalFormat n16{Colorimetry::BT709, Range::Narrow, 16};
    CHECK(n16.whiteCode() == 60160 && n16.blackCode() == 4096, "16-bit narrow");
}

struct Expect { const char *name; Level level; int y, cb, cr; };

// SMPTE RP 219-2002, 10-bit Y'CbCr values (BT.709).
static const Expect kTable[] = {
    {"75% white", Level::grey(0.75), 721, 512, 512},
    {"75% yellow", {0.75, 0.75, 0}, 674, 176, 543},
    {"75% cyan", {0, 0.75, 0.75}, 581, 589, 176},
    {"75% green", {0, 0.75, 0}, 534, 253, 207},
    {"75% magenta", {0.75, 0, 0.75}, 251, 771, 817},
    {"75% red", {0.75, 0, 0}, 204, 435, 848},
    {"75% blue", {0, 0, 0.75}, 111, 848, 481},
    {"40% grey", Level::grey(0.40), 414, 512, 512},
    {"100% cyan", {0, 1, 1}, 754, 615, 64},
    {"100% yellow", {1, 1, 0}, 877, 64, 553},
    {"100% red", {1, 0, 0}, 250, 409, 960},
    {"100% blue", {0, 0, 1}, 127, 960, 471},
    {"100% white", Level::grey(1.0), 940, 512, 512},
    {"+I", {0.412545, 0.166946, 0.0}, 245, 412, 629},
    {"-I", {0.0, 0.245600, 0.412545}, 244, 612, 395},
    {"+Q", {0.253605, 0.0, 0.470286}, 141, 697, 606},
    {"0% black", Level::grey(0.0), 64, 512, 512},
    {"15% grey", Level::grey(0.15), 195, 512, 512},
    {"PLUGE -2%", Level::grey(-0.02), 46, 512, 512},
    {"PLUGE +2%", Level::grey(0.02), 82, 512, 512},
    {"PLUGE +4%", Level::grey(0.04), 99, 512, 512},
};

static void testRp219Table()
{
    for (const Expect &e : kTable) {
        const YCbCr v = toYCbCr(e.level, fmt10());
        CHECK(v.y == e.y && v.cb == e.cb && v.cr == e.cr, "%s: got %d/%d/%d want %d/%d/%d", e.name, v.y, v.cb, v.cr, e.y,
              e.cb, e.cr);
    }
}

static void sample(const QImage &img, const SignalFormat &f, int x, int y, YCbCr &out, int &r, int &g, int &b)
{
    readCodes(img, f, x, y, r, g, b);
    out = codesToYCbCr(r, g, b, f);
}

static void expectAt(const QImage &img, const SignalFormat &f, int x, int y, const Expect &e, int tol)
{
    YCbCr v;
    int r, g, b;
    sample(img, f, x, y, v, r, g, b);
    const bool ok = std::abs(v.y - e.y) <= tol && std::abs(v.cb - e.cb) <= tol && std::abs(v.cr - e.cr) <= tol;
    CHECK(ok, "%s at (%d,%d): got Y'CbCr %d/%d/%d (R'G'B' %d/%d/%d) want %d/%d/%d", e.name, x, y, v.y, v.cb, v.cr, r, g, b,
          e.y, e.cb, e.cr);
}

static const Expect &row(const char *name)
{
    for (const Expect &e : kTable)
        if (qstrcmp(e.name, name) == 0)
            return e;
    return kTable[0];
}

static void testRp219Render(int scale)
{
    const Pattern *p = PatternRegistry::find(QStringLiteral("smpte_rp219"));
    CHECK(p != nullptr, "pattern registered");
    const SignalFormat f = fmt10();
    Canvas c(QSize(1920 * scale, 1080 * scale), f);
    p->render(c, withDefaults(p->schema(), {}));
    const QImage &img = c.image();
    auto X = [scale](int x) { return x * scale; };
    // Row 1 bars (y = 300)
    const int y1 = 300 * scale;
    expectAt(img, f, X(100), y1, row("40% grey"), 0);
    const char *bars[] = {"75% white", "75% yellow", "75% cyan", "75% green", "75% magenta", "75% red", "75% blue"};
    const int bx[] = {240, 446, 652, 858, 1062, 1268, 1474, 1680};
    for (int i = 0; i < 7; ++i) {
        // Tolerance 1: Y'CbCr computed back from rounded R'G'B' codes.
        expectAt(img, f, X(bx[i]), y1, row(bars[i]), 1);
        expectAt(img, f, X(bx[i + 1]) - 1, y1, row(bars[i]), 1);
    }
    expectAt(img, f, X(1800), y1, row("40% grey"), 0);
    // Row 2
    const int y2 = 675 * scale;
    expectAt(img, f, X(100), y2, row("100% cyan"), 1);
    expectAt(img, f, X(300), y2, row("-I"), 1);
    expectAt(img, f, X(1000), y2, row("75% white"), 0);
    expectAt(img, f, X(1800), y2, row("100% blue"), 1);
    // Row 3
    const int y3 = 765 * scale;
    expectAt(img, f, X(100), y3, row("100% yellow"), 1);
    expectAt(img, f, X(300), y3, row("+Q"), 1);
    expectAt(img, f, X(1800), y3, row("100% red"), 1);
    int r, g, b;
    readCodes(img, f, X(446), y3, r, g, b);
    CHECK(r == 64 && g == 64 && b == 64, "ramp starts at black (%d)", r);
    readCodes(img, f, X(1680) - 1, y3, r, g, b);
    CHECK(r == 940 && g == 940 && b == 940, "ramp ends at white (%d)", r);
    readCodes(img, f, X(1063), y3, r, g, b);
    CHECK(r > 450 && r < 560, "ramp midpoint near 50%% (%d)", r);
    // Row 4
    const int y4 = 1000 * scale;
    expectAt(img, f, X(100), y4, row("15% grey"), 0);
    expectAt(img, f, X(400), y4, row("0% black"), 0);
    expectAt(img, f, X(700), y4, row("100% white"), 0);
    expectAt(img, f, X(1000), y4, row("0% black"), 0);
    expectAt(img, f, X(1130), y4, row("PLUGE -2%"), 0);
    expectAt(img, f, X(1197), y4, row("PLUGE -2%"), 0);
    expectAt(img, f, X(1198), y4, row("0% black"), 0);
    expectAt(img, f, X(1268), y4, row("PLUGE +2%"), 0);
    expectAt(img, f, X(1336), y4, row("0% black"), 0);
    expectAt(img, f, X(1406), y4, row("PLUGE +4%"), 0);
    expectAt(img, f, X(1474), y4, row("0% black"), 0);
    expectAt(img, f, X(1129), y4, row("0% black"), 0);
    expectAt(img, f, X(1800), y4, row("15% grey"), 0);
    // Row boundaries: pattern 1 ends at line 630, pattern 4 starts at 810.
    readCodes(img, f, X(500), X(629) + scale - 1, r, g, b);
    CHECK(r == 721 && g == 721 && b == 64, "last line of pattern 1 is yellow (%d %d %d)", r, g, b);
    readCodes(img, f, X(500), X(630), r, g, b);
    CHECK(r == 721 && g == 721 && b == 721, "first line of pattern 2 is 75%% white (%d %d %d)", r, g, b);
}

static void testFullRange8()
{
    const Pattern *p = PatternRegistry::find(QStringLiteral("smpte_rp219"));
    const SignalFormat f{Colorimetry::BT709, Range::Full, 8};
    Canvas c(QSize(1920, 1080), f);
    p->render(c, withDefaults(p->schema(), {}));
    int r, g, b;
    readCodes(c.image(), f, 500, 300, r, g, b);
    CHECK(r == 191 && g == 191 && b == 0, "full-range 8-bit 75%% yellow = 191,191,0 (%d %d %d)", r, g, b);
    readCodes(c.image(), f, 1150, 1000, r, g, b);
    CHECK(r == 0, "full-range PLUGE -2%% clips to 0 (%d)", r);
    readCodes(c.image(), f, 1420, 1000, r, g, b);
    CHECK(r == 10, "full-range PLUGE +4%% = 10 (%d)", r);
}

static void testOtherPatterns()
{
    const SignalFormat f = fmt10();
    for (const Pattern *p : PatternRegistry::all()) {
        Canvas c(QSize(1280, 720), f);
        p->render(c, withDefaults(p->schema(), {}));
        const auto regs = p->regions(QSize(1280, 720), withDefaults(p->schema(), {}));
        CHECK(!regs.isEmpty(), "%s has regions", qPrintable(p->id()));
    }
    // EBU 100/0/75/0: first bar 100% white, second 75% yellow, last black.
    const Pattern *ebu = PatternRegistry::find(QStringLiteral("bars_full"));
    Canvas c(QSize(1920, 1080), f);
    ebu->render(c, withDefaults(ebu->schema(), {}));
    int r, g, b;
    readCodes(c.image(), f, 10, 500, r, g, b);
    CHECK(r == 940 && g == 940 && b == 940, "EBU white bar 100%%");
    readCodes(c.image(), f, 250, 500, r, g, b);
    CHECK(r == 721 && g == 721 && b == 64, "EBU yellow 75%%");
    readCodes(c.image(), f, 1910, 500, r, g, b);
    CHECK(r == 64 && g == 64 && b == 64, "EBU black bar");
    // Greyscale 11 step: step 4 = 40%.
    const Pattern *grey = PatternRegistry::find(QStringLiteral("greyscale"));
    Canvas cg(QSize(1100, 100), f);
    grey->render(cg, withDefaults(grey->schema(), {}));
    readCodes(cg.image(), f, 450, 50, r, g, b);
    CHECK(r == 414, "greyscale 40%% step = 414 (%d)", r);
    // Checkerboard 1 px alternates.
    const Pattern *chk = PatternRegistry::find(QStringLiteral("checker"));
    Canvas cc(QSize(64, 64), f);
    chk->render(cc, withDefaults(chk->schema(), {}));
    int r2;
    readCodes(cc.image(), f, 0, 0, r, g, b);
    readCodes(cc.image(), f, 1, 0, r2, g, b);
    CHECK(r == 940 && r2 == 64, "checker alternates (%d %d)", r, r2);
}

static void testPresetsAndProtection()
{
    const auto presets = builtinPresets();
    CHECK(presets.size() >= 10, "presets present (%d)", int(presets.size()));
    Renderer renderer;
    for (const Preset &p : presets) {
        RenderTarget t{QSize(960, 540), p.card.signal, QStringLiteral("Test"), false};
        const QImage img = renderer.render(p.card, t, 1.25);
        CHECK(!img.isNull() && img.size() == QSize(960, 540), "preset renders: %s", qPrintable(p.card.name));
    }
    CardTemplate t = defaultCard();
    t.layers.push_back(LayerInstance::create(QStringLiteral("motion"), QStringLiteral("Star")));
    auto w = checkProtection(t, QSize(1920, 1080), &renderer.images());
    CHECK(w.size() == 1, "star over bars warns (%d)", int(w.size()));
    t.layers.last().props[QStringLiteral("allowOverlap")] = true;
    w = checkProtection(t, QSize(1920, 1080), &renderer.images());
    CHECK(w.isEmpty(), "allowOverlap silences warning");
    t.layers.last().props[QStringLiteral("allowOverlap")] = false;
    t.layers.last().visible = false;
    CHECK(checkProtection(t, QSize(1920, 1080), &renderer.images()).isEmpty(), "hidden layers ignored");
}

static void testTemplateRoundTrip()
{
    CardTemplate t = builtinPresets()[1].card;
    t.signal.range = Range::Full;
    t.signal.bits = 12;
    t.fields[QStringLiteral("venue")] = QStringLiteral("Hall 3");
    const QJsonObject j = t.toJson();
    const CardTemplate u = CardTemplate::fromJson(j);
    CHECK(u.toJson() == j, "template JSON round trip");
    CHECK(u.layers.size() == t.layers.size() && u.layers[0].children.size() == 1, "layers and children survive");
}

static void testTokens()
{
    const QDateTime tenMin(QDate(2026, 1, 1), QTime(0, 10, 0));
    CHECK(timeOfDayTimecode(tenMin, 30000, 1001) == QLatin1String("00:10:00;00"),
          "drop-frame at 10 min: %s", qPrintable(timeOfDayTimecode(tenMin, 30000, 1001)));
    const QDateTime t2(QDate(2026, 1, 1), QTime(1, 2, 3, 500));
    CHECK(timeOfDayTimecode(t2, 25, 1) == QLatin1String("01:02:03:12"), "25p timecode: %s",
          qPrintable(timeOfDayTimecode(t2, 25, 1)));
    CardTemplate t = defaultCard();
    t.fields[QStringLiteral("venue")] = QStringLiteral("Hall 3");
    TokenContext ctx{&t, QStringLiteral("LED L"), QSize(1920, 1080), t.signal, tenMin};
    CHECK(expandTokens(QStringLiteral("{output} @ {venue} {format} {unknown}"), ctx) ==
              QLatin1String("LED L @ Hall 3 1080p50 {unknown}"),
          "tokens: %s", qPrintable(expandTokens(QStringLiteral("{output} @ {venue} {format} {unknown}"), ctx)));
}

static void testFiles()
{
    QTemporaryDir dir;
    CardTemplate t = defaultCard();
    ExportJob job;
    job.folder = dir.path();
    job.sizes = {QSize(1920, 1080), QSize(1280, 720)};
    job.fileFormat = ExportJob::FileFormat::PNG;
    ExportResult r = runExport(t, job);
    CHECK(r.ok() && r.files.size() == 2, "png export: %s", qPrintable(r.error));
    if (r.ok()) {
        QImage back(r.files.first());
        CHECK(back.depth() == 64, "16-bit PNG written (depth %d)", back.depth());
        const QRgba64 px = back.pixelColor(1150, 1000).rgba64();
        CHECK((px.red() >> 6) == 46, "PNG keeps PLUGE -2%% = 46 (%d)", px.red() >> 6);
    }
    job.fileFormat = ExportJob::FileFormat::TIFF;
    job.sizes = {QSize(1920, 1080)};
    r = runExport(t, job);
    CHECK(r.ok() && r.files.size() == 1, "tiff export: %s", qPrintable(r.error));
    if (r.ok()) {
        QFile f(r.files.first());
        f.open(QIODevice::ReadOnly);
        const QByteArray d = f.readAll();
        CHECK(d.startsWith("II") && qFromLittleEndian<quint16>(d.constData() + 2) == 42, "TIFF header");
        CHECK(d.size() > 1920 * 1080 * 6, "TIFF holds 16-bit RGB data");
        // First pixel: 40% grey = 414 << 6
        const quint16 r0 = qFromLittleEndian<quint16>(d.constData() + 8);
        CHECK(r0 == (414 << 6), "TIFF first sample = 414<<6 (%d)", r0 >> 6);
    }
}

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    testEncoding();
    testRp219Table();
    testRp219Render(1);
    testRp219Render(2);
    testFullRange8();
    testOtherPatterns();
    testPresetsAndProtection();
    testTemplateRoundTrip();
    testTokens();
    testFiles();
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
