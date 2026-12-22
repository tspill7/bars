#include "presets.h"

namespace bars {

namespace {

CardTemplate card(const QString &name, const QString &pattern, const QVariantMap &props = {})
{
    CardTemplate t;
    t.name = name;
    t.patternId = pattern;
    t.patternProps = props;
    t.fields[QStringLiteral("show")] = QStringLiteral("Show name");
    t.fields[QStringLiteral("venue")] = QStringLiteral("Venue");
    return t;
}

LayerInstance layer(const QString &type, const QString &name, const QVariantMap &props)
{
    return LayerInstance::create(type, name, props);
}

LayerInstance starWithLogo(double size, bool overBars)
{
    LayerInstance star = layer(QStringLiteral("motion"), QStringLiteral("Centre star"),
                               {{QStringLiteral("size"), size},
                                {QStringLiteral("rotate"), 30},
                                {QStringLiteral("allowOverlap"), overBars}});
    star.children.push_back(layer(QStringLiteral("image"), QStringLiteral("Logo in star"),
                                  {{QStringLiteral("height"), 42}, {QStringLiteral("source"), QStringLiteral("brand:logo")}}));
    return star;
}

} // namespace

CardTemplate defaultCard() { return builtinPresets().first().card; }

QVector<Preset> builtinPresets()
{
    QVector<Preset> list;
    const QString barsCat = QStringLiteral("Colour bars");
    const QString levelCat = QStringLiteral("Levels");
    const QString geoCat = QStringLiteral("Geometry");
    const QString identCat = QStringLiteral("Ident & branded");
    const QString ledCat = QStringLiteral("LED & projection");

    list.push_back({barsCat, card(QStringLiteral("SMPTE HD bars"), QStringLiteral("smpte_rp219"))});

    {
        CardTemplate t = card(QStringLiteral("SMPTE bars + star ident"), QStringLiteral("smpte_rp219"));
        t.layers.push_back(starWithLogo(26, true));
        t.layers.push_back(layer(QStringLiteral("text"), QStringLiteral("Output name"),
                                 {{QStringLiteral("text"), QStringLiteral("{output}")},
                                  {QStringLiteral("y"), 9},
                                  {QStringLiteral("size"), 5},
                                  {QStringLiteral("allowOverlap"), true}}));
        t.layers.push_back(layer(QStringLiteral("text"), QStringLiteral("Format & clock"),
                                 {{QStringLiteral("text"), QStringLiteral("{format}  ·  {timecode}")},
                                  {QStringLiteral("y"), 50},
                                  {QStringLiteral("x"), 50},
                                  {QStringLiteral("size"), 3},
                                  {QStringLiteral("bold"), false},
                                  {QStringLiteral("allowOverlap"), true}}));
        // Keep the info line clear of the star.
        t.layers.last().props[QStringLiteral("y")] = 75;
        list.push_back({barsCat, t});
    }

    list.push_back({barsCat, card(QStringLiteral("EBU bars 100/0/75/0"), QStringLiteral("bars_full"))});
    list.push_back({barsCat, card(QStringLiteral("EBU bars 100/0/100/0"), QStringLiteral("bars_full"),
                                  {{QStringLiteral("preset"), QStringLiteral("ebu100")}})});
    list.push_back({barsCat, card(QStringLiteral("SMPTE HD bars 100%"), QStringLiteral("smpte_rp219"),
                                  {{QStringLiteral("amplitude"), QStringLiteral("100")}})});

    list.push_back({levelCat, card(QStringLiteral("PLUGE & clipping"), QStringLiteral("pluge"))});
    list.push_back({levelCat, card(QStringLiteral("Greyscale 11-step"), QStringLiteral("greyscale"))});
    list.push_back({levelCat, card(QStringLiteral("Ramps: grey, R, G, B"), QStringLiteral("ramp"),
                                   {{QStringLiteral("channel"), QStringLiteral("stack")}})});
    list.push_back({levelCat, card(QStringLiteral("10-bit banding check"), QStringLiteral("ramp"),
                                   {{QStringLiteral("from"), 20}, {QStringLiteral("to"), 30}})});
    list.push_back({levelCat, card(QStringLiteral("Full-field white"), QStringLiteral("fullfield"))});

    {
        CardTemplate t = card(QStringLiteral("Geometry & safe areas"), QStringLiteral("crosshatch"),
                              {{QStringLiteral("lineLevel"), 75}});
        t.layers.push_back(layer(QStringLiteral("safearea"), QStringLiteral("Safe areas"),
                                 {{QStringLiteral("a43"), true}, {QStringLiteral("colour"), QStringLiteral("#ffb000")}}));
        list.push_back({geoCat, t});
    }
    list.push_back({geoCat, card(QStringLiteral("1-pixel checkerboard"), QStringLiteral("checker"))});
    list.push_back({geoCat, card(QStringLiteral("Zone plate"), QStringLiteral("zoneplate"))});

    {
        CardTemplate t = card(QStringLiteral("LED cabinet map"), QStringLiteral("ledmap"));
        t.layers.push_back(layer(QStringLiteral("text"), QStringLiteral("Output & resolution"),
                                 {{QStringLiteral("text"), QStringLiteral("{output}\n{resolution}")},
                                  {QStringLiteral("size"), 5}}));
        list.push_back({ledCat, t});
    }

    {
        CardTemplate t = card(QStringLiteral("Output ident"), QStringLiteral("crosshatch"),
                              {{QStringLiteral("bgLevel"), 8},
                               {QStringLiteral("lineLevel"), 30},
                               {QStringLiteral("circle"), false},
                               {QStringLiteral("centreCross"), false}});
        t.layers.push_back(layer(QStringLiteral("circle"), QStringLiteral("Aspect circle"),
                                 {{QStringLiteral("colour"), QStringLiteral("#7f7f7f")}, {QStringLiteral("lineWidth"), 2}}));
        t.layers.push_back(starWithLogo(30, false));
        t.layers.push_back(layer(QStringLiteral("text"), QStringLiteral("Output name"),
                                 {{QStringLiteral("text"), QStringLiteral("{output}")}, {QStringLiteral("y"), 12}, {QStringLiteral("size"), 7}}));
        t.layers.push_back(layer(QStringLiteral("text"), QStringLiteral("Show & venue"),
                                 {{QStringLiteral("text"), QStringLiteral("{show}  ·  {venue}")},
                                  {QStringLiteral("y"), 78},
                                  {QStringLiteral("size"), 3.2},
                                  {QStringLiteral("bold"), false},
                                  {QStringLiteral("box"), false}}));
        t.layers.push_back(layer(QStringLiteral("text"), QStringLiteral("Signal info"),
                                 {{QStringLiteral("text"), QStringLiteral("{format}  ·  {signal}  ·  {time}")},
                                  {QStringLiteral("y"), 85},
                                  {QStringLiteral("size"), 2.4},
                                  {QStringLiteral("bold"), false},
                                  {QStringLiteral("box"), false},
                                  {QStringLiteral("colour"), QStringLiteral("#bfbfbf")}}));
        t.layers.push_back(layer(QStringLiteral("safearea"), QStringLiteral("Safe areas"),
                                 {{QStringLiteral("labels"), false}, {QStringLiteral("colour"), QStringLiteral("#5f5f5f")},
                                  {QStringLiteral("centreMark"), false}}));
        t.layers.push_back(layer(QStringLiteral("motionbar"), QStringLiteral("Motion bar"),
                                 {{QStringLiteral("y"), 97.5}, {QStringLiteral("height"), 2}}));
        list.push_back({identCat, t});
    }

    {
        CardTemplate t = card(QStringLiteral("Branded holding card"), QStringLiteral("fullfield"),
                              {{QStringLiteral("colour"), QStringLiteral("black")}});
        t.layers.push_back(layer(QStringLiteral("box"), QStringLiteral("Lower band"),
                                 {{QStringLiteral("width"), 100}, {QStringLiteral("height"), 16}, {QStringLiteral("y"), 84}}));
        t.layers.push_back(layer(QStringLiteral("image"), QStringLiteral("Logo"),
                                 {{QStringLiteral("height"), 30}, {QStringLiteral("y"), 40}}));
        t.layers.push_back(layer(QStringLiteral("text"), QStringLiteral("Show name"),
                                 {{QStringLiteral("text"), QStringLiteral("{show}")},
                                  {QStringLiteral("y"), 81},
                                  {QStringLiteral("size"), 5},
                                  {QStringLiteral("box"), false}}));
        t.layers.push_back(layer(QStringLiteral("text"), QStringLiteral("Clock"),
                                 {{QStringLiteral("text"), QStringLiteral("{venue}  ·  {time}")},
                                  {QStringLiteral("y"), 88.5},
                                  {QStringLiteral("size"), 2.6},
                                  {QStringLiteral("bold"), false},
                                  {QStringLiteral("box"), false},
                                  {QStringLiteral("colour"), QStringLiteral("brand:accent")}}));
        t.layers.push_back(layer(QStringLiteral("motionbar"), QStringLiteral("Motion bar"),
                                 {{QStringLiteral("y"), 99}, {QStringLiteral("height"), 1}, {QStringLiteral("period"), 4}}));
        list.push_back({identCat, t});
    }
    return list;
}

} // namespace bars
