#include "asi_source.h"
#include "astro.h"
#include "fisheye_model.h"
#include "fisheye_viewer.h"
#include "sim_source.h"
#include "star_calibrator.h"
#include "star_catalog.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QMainWindow>
#include <QStatusBar>
#include <QTimer>

#include <memory>

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setApplicationName("fisheye-viewer");
    app.setApplicationVersion("1.0");

    QCommandLineParser parser;
    parser.setApplicationDescription(
        "Visualiseur fisheye aplanisse pour camera ZWO ASI.\n"
        "Molette: zoom, clic droit: deplacement, C: calibration, S: sauvegarde, R: reset,\n"
        "M: marques d'etoiles, +/-: exposition.");
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption optSim("sim", "utiliser la source de simulation au lieu de la camera");
    QCommandLineOption optDevice("device", "index de la camera ZWO", "index", "0");
    QCommandLineOption optCatalog("catalog", "catalogue CSV (nom,ra_deg,dec_deg,mag)", "fichier",
                                  "data/stars_bright.csv");
    QCommandLineOption optLat("lat", "latitude du site en degres", "deg", "48.8566");
    QCommandLineOption optLon("lon", "longitude est du site en degres", "deg", "2.3522");
    QCommandLineOption optExposure("exposure", "exposition en microsecondes", "us", "1000000");
    QCommandLineOption optGain("gain", "gain camera", "valeur", "150");
    QCommandLineOption optFov("fov", "FOV horizontale initiale en degres", "deg", "100");
    QCommandLineOption optModel("model", "charger une calibration existante", "fichier");
    QCommandLineOption optAccel("time-accel", "acceleration du temps (simulation)", "x", "300");
    parser.addOptions({optSim, optDevice, optCatalog, optLat, optLon, optExposure, optGain,
                       optFov, optModel, optAccel});
    parser.process(app);

    const bool sim = parser.isSet(optSim);
    astro::Site site;
    site.latDeg = parser.value(optLat).toDouble();
    site.lonEastDeg = parser.value(optLon).toDouble();

    FisheyeModel model;
    model.cx = 1920.0;
    model.cy = 1080.0;
    model.f = 900.0;
    if (parser.isSet(optModel)) model.load(parser.value(optModel).toStdString());

    const std::string catalogPath = parser.value(optCatalog).toStdString();
    std::vector<CatalogStar> catalog = loadCatalog(catalogPath);

    std::unique_ptr<FrameSource> source;
    if (sim) {
        model.cx = 960.0;
        model.cy = 540.0;
        model.f = 450.0;
        if (parser.isSet(optModel)) model.load(parser.value(optModel).toStdString());
        source = std::make_unique<SimSource>(1920, 1080, model, catalog, site,
                                             parser.value(optAccel).toDouble());
    } else {
#ifdef HAVE_ASI
        auto asi = std::make_unique<AsiSource>(parser.value(optDevice).toInt(),
                                               parser.value(optExposure).toInt(),
                                               parser.value(optGain).toInt());
        std::string error;
        if (!asi->start(error)) {
            fprintf(stderr, "camera ZWO: %s\nbascule en mode simulation\n", error.c_str());
            model.cx = 960.0;
            model.cy = 540.0;
            model.f = 450.0;
            source = std::make_unique<SimSource>(1920, 1080, model, catalog, site,
                                                 parser.value(optAccel).toDouble());
        } else {
            source = std::move(asi);
        }
#else
        fprintf(stderr, "compile sans SDK ZWO (HAVE_ASI) : mode simulation\n");
        source = std::make_unique<SimSource>(1920, 1080, model, catalog, site,
                                             parser.value(optAccel).toDouble());
#endif
    }

    QMainWindow window;
    window.setWindowTitle("Fisheye aplanisse - ZWO ASI678MC");
    auto* viewer = new FisheyeViewer(&window);
    viewer->setFrameSource(source.get());
    viewer->setSite(site);
    viewer->setCatalog(catalog);
    viewer->setModel(model);
    window.setCentralWidget(viewer);
    window.statusBar()->showMessage(QString("source: %1 | catalogue: %2 etoiles")
                                        .arg(source->describe().c_str())
                                        .arg(catalog.size()));

    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, viewer, &FisheyeViewer::tick);
    timer.start(33);
    window.resize(1400, 800);
    window.show();
    return app.exec();
}
