#include "exporter.h"
#include "mainwindow.h"
#include "presets.h"
#include "renderer.h"
#include "theme.h"

#include <algorithm>
#include <cmath>
#include <QApplication>
#include <QCommandLineParser>
#include <QFileInfo>
#include <QScreen>
#include <QSettings>
#include <QTimer>
#include <cstdio>

using namespace bars;

static bool findCard(const QString &spec, CardTemplate *out)
{
    if (QFileInfo::exists(spec))
        return CardTemplate::load(spec, out);
    for (const Preset &p : builtinPresets())
        if (p.card.name.compare(spec, Qt::CaseInsensitive) == 0) {
            *out = p.card;
            return true;
        }
    return false;
}

// Command-line rendering, e.g.  Bars --render "SMPTE HD bars" --size 3840x2160 --out bars.png
static int renderCli(const QCommandLineParser &cli)
{
    CardTemplate card;
    if (!findCard(cli.value(QStringLiteral("render")), &card)) {
        std::fprintf(stderr, "Unknown card or file: %s\n", qPrintable(cli.value(QStringLiteral("render"))));
        return 2;
    }
    QSize size = card.format.size();
    if (cli.isSet(QStringLiteral("size"))) {
        const QStringList wh = cli.value(QStringLiteral("size")).toLower().split(QLatin1Char('x'));
        if (wh.size() == 2)
            size = QSize(wh[0].toInt(), wh[1].toInt());
    }
    if (cli.isSet(QStringLiteral("range")))
        card.signal.range = rangeFromId(cli.value(QStringLiteral("range")));
    if (cli.isSet(QStringLiteral("bits")))
        card.signal.bits = cli.value(QStringLiteral("bits")).toInt();
    const QString out = cli.value(QStringLiteral("out"));
    if (out.isEmpty() || size.width() < 16 || size.height() < 16) {
        std::fprintf(stderr, "Need --out <file> and a valid --size\n");
        return 2;
    }
    Renderer r;
    RenderTarget t{size, card.signal, cli.value(QStringLiteral("output-name")), false};
    const QImage img = r.render(card, t, cli.value(QStringLiteral("time")).toDouble());
    const bool tiff = out.endsWith(QLatin1String(".tif"), Qt::CaseInsensitive) || out.endsWith(QLatin1String(".tiff"), Qt::CaseInsensitive);
    QString err;
    if (!writeImageFile(img, card.signal, out, tiff ? ExportJob::FileFormat::TIFF : ExportJob::FileFormat::PNG, &err)) {
        std::fprintf(stderr, "%s\n", qPrintable(err));
        return 1;
    }
    std::printf("Wrote %s (%dx%d, %s)\n", qPrintable(out), size.width(), size.height(), qPrintable(card.signal.describe()));
    return 0;
}

int main(int argc, char **argv)
{
    QApplication::setApplicationName(QStringLiteral("Bars"));
    QApplication::setOrganizationName(QStringLiteral("Bars"));
    QApplication::setApplicationVersion(QStringLiteral(BARS_VERSION));

    // Switch to offscreen rendering for command-line renders before the GUI starts.
    for (int i = 1; i < argc; ++i)
        if (qstrcmp(argv[i], "--render") == 0 || qstrcmp(argv[i], "--list-cards") == 0)
            if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
                qputenv("QT_QPA_PLATFORM", "offscreen");

    QApplication app(argc, argv);
    QCommandLineParser cli;
    cli.setApplicationDescription(QStringLiteral("Bars — broadcast & AV test card generator"));
    cli.addHelpOption();
    cli.addVersionOption();
    cli.addPositionalArgument(QStringLiteral("card"), QStringLiteral("Card file (.bars) to open"));
    cli.addOption({QStringLiteral("render"), QStringLiteral("Render a card (file or built-in name) without the GUI."), QStringLiteral("card")});
    cli.addOption({QStringLiteral("out"), QStringLiteral("Output file for --render (.png or .tif)."), QStringLiteral("file")});
    cli.addOption({QStringLiteral("size"), QStringLiteral("Render size, e.g. 3840x2160."), QStringLiteral("WxH")});
    cli.addOption({QStringLiteral("time"), QStringLiteral("Animation time in seconds."), QStringLiteral("s"), QStringLiteral("0")});
    cli.addOption({QStringLiteral("range"), QStringLiteral("narrow or full."), QStringLiteral("range")});
    cli.addOption({QStringLiteral("bits"), QStringLiteral("8, 10, 12 or 16."), QStringLiteral("bits")});
    cli.addOption({QStringLiteral("output-name"), QStringLiteral("Value for the {output} token."), QStringLiteral("name"), QStringLiteral("Output 1")});
    cli.addOption({QStringLiteral("list-cards"), QStringLiteral("List built-in cards.")});
    cli.addOption({QStringLiteral("screenshot"), QStringLiteral("Save a screenshot of the main window and quit (testing)."), QStringLiteral("file")});
    cli.addOption({QStringLiteral("explain"), QStringLiteral("Start in explain mode showing this key (testing)."), QStringLiteral("key")});
    cli.addOption({QStringLiteral("select"), QStringLiteral("Select the layer with this name (testing)."), QStringLiteral("name")});
    cli.addOption({QStringLiteral("skill"), QStringLiteral("Skill level 0-2 (testing)."), QStringLiteral("n")});
    cli.process(app);

    if (cli.isSet(QStringLiteral("list-cards"))) {
        for (const Preset &p : builtinPresets())
            std::printf("%s / %s\n", qPrintable(p.category), qPrintable(p.card.name));
        return 0;
    }
    if (cli.isSet(QStringLiteral("render")))
        return renderCli(cli);

    applyBarsTheme(app);
    if (cli.isSet(QStringLiteral("skill")))
        QSettings().setValue(QStringLiteral("skill"), cli.value(QStringLiteral("skill")).toInt());
    MainWindow w;
    const QStringList files = cli.positionalArguments();
    if (!files.isEmpty()) {
        CardTemplate c;
        if (QFileInfo::exists(files.first()))
            w.openFile(files.first());
        else if (findCard(files.first(), &c))
            w.loadCard(c);
    }
    w.show();

    if (cli.isSet(QStringLiteral("screenshot"))) {
        const QString shot = cli.value(QStringLiteral("screenshot"));
        if (cli.isSet(QStringLiteral("select"))) {
            const QString name = cli.value(QStringLiteral("select"));
            QTimer::singleShot(200, &w, [&w, name] { w.selectLayerNamed(name); });
        }
        QTimer::singleShot(300, &w, [&w, &cli] {
            if (cli.isSet(QStringLiteral("explain"))) {
                w.setExplainMode(true);
                w.showExplain(cli.value(QStringLiteral("explain")));
            }
        });
        QTimer::singleShot(1500, &w, [&w, shot] {
            w.grab().save(shot);
            QApplication::quit();
        });
    }
    return app.exec();
}
