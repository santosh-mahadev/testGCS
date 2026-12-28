// Optional Qt 6 Widgets testbed for MapCore; no aircraft interfaces.
#include "drishti/map_core.hpp"
#include <QApplication>
#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QPushButton>
#include <QCheckBox>
#include <QStandardPaths>
#include <QImage>
#include <QPainter>
#include <QBuffer>
#include <QPixmap>
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>
#include <array>
#include <cmath>
#include <filesystem>

using namespace drishti::maps;
namespace {
struct GridResult { QImage image; int loaded=0, cached=0, missing=0, errors=0; };
NetworkReply syntheticTile(const std::string&) {
    QImage img(256,256,QImage::Format_RGB32); img.fill(QColor("#253c3a"));
    QPainter p(&img);
    p.setPen(QPen(QColor("#4c7164"),1));
    for(int i=0;i<256;i+=32){p.drawLine(i,0,i,256);p.drawLine(0,i,256,i);}
    p.setPen(QPen(QColor("#7cbca5"),2));p.drawRect(1,1,253,253);
    p.setPen(Qt::white);p.drawText(img.rect(),Qt::AlignCenter,"SYNTHETIC\nTEST TILE");
    p.end();
    QByteArray bytes; QBuffer buffer(&bytes);buffer.open(QIODevice::WriteOnly);img.save(&buffer,"PNG");
    const auto* begin=reinterpret_cast<const unsigned char*>(bytes.constData());
    return {Bytes(begin,begin+bytes.size()),false};
}
GridResult loadGrid(const Provider& provider,Tile center,Mode mode,std::filesystem::path cache,bool demo) {
    GridResult r; r.image=QImage(768,768,QImage::Format_RGB32);r.image.fill(QColor("#111b20"));
    QPainter painter(&r.image);
    const TileService svc(TileStore(std::move(cache)),demo ? Fetch(syntheticTile) : Fetch(fetchHttpsTile));
    const int n=1<<center.z;
    for(int j=-1;j<=1;++j)for(int i=-1;i<=1;++i) {
        int y=static_cast<int>(center.y)+j, x=(static_cast<int>(center.x)+i+n)%n;
        QRect dest((i+1)*256,(j+1)*256,256,256);
        if(y<0||y>=n){++r.missing;continue;}
        auto result=svc.tile(provider,{center.z,static_cast<unsigned>(x),static_cast<unsigned>(y)},mode);
        QImage tile;
        if(!result.data.empty()) tile.loadFromData(reinterpret_cast<const uchar*>(result.data.data()),static_cast<int>(result.data.size()));
        if(!tile.isNull()) {painter.drawImage(dest,tile);++r.loaded;if(result.status==Status::Cached)++r.cached;}
        else {painter.fillRect(dest,QColor("#16262c"));painter.setPen(QColor("#82949a"));painter.drawText(dest,Qt::AlignCenter,"No coverage");if(result.status==Status::Missing)++r.missing;else ++r.errors;}
    }
    painter.end();return r;
}
}
int main(int argc,char** argv) {
    QApplication app(argc,argv);QWidget window;window.setWindowTitle("testGCS — Map Testbed");
    auto* root=new QVBoxLayout(&window);auto* form=new QFormLayout;
    auto* source=new QComboBox;source->addItems({"Synthetic cache demo","Authorized HTTPS XYZ"});
    auto* endpoint=new QLineEdit;endpoint->setPlaceholderText("https://your-authorized-host/{z}/{x}/{y}.png");
    auto* providerId=new QLineEdit("authorized-v1");auto* attribution=new QLineEdit;
    auto* license=new QLineEdit;license->setPlaceholderText("Permanent offline authorization reference");
    auto* permanent=new QCheckBox("Source explicitly permits permanent offline copies");
    auto* mode=new QComboBox;mode->addItems({"Online only","Cache first","Offline only"});mode->setCurrentIndex(1);
    auto* lat=new QDoubleSpinBox;lat->setRange(-85.0,85.0);lat->setDecimals(6);
    auto* lon=new QDoubleSpinBox;lon->setRange(-180,180);lon->setDecimals(6);
    auto* zoom=new QSpinBox;zoom->setRange(1,23);zoom->setValue(3);
    form->addRow("Source",source);form->addRow("Endpoint",endpoint);form->addRow("Provider ID",providerId);
    form->addRow("Attribution",attribution);form->addRow("Offline rights",license);form->addRow(permanent);
    auto* fields=new QHBoxLayout;fields->addWidget(lat);fields->addWidget(lon);fields->addWidget(zoom);
    form->addRow("Latitude / Longitude / Zoom",fields);form->addRow("Access mode",mode);
    root->addLayout(form);auto* load=new QPushButton("Load map area");root->addWidget(load);
    auto* map=new QLabel;map->setMinimumSize(384,384);map->setAlignment(Qt::AlignCenter);
    root->addWidget(map,1);auto* credit=new QLabel("Synthetic data only");credit->setWordWrap(true);root->addWidget(credit);
    auto* status=new QLabel("Ready — select a source");root->addWidget(status);
    auto* watcher=new QFutureWatcher<GridResult>(&window);
    const auto path=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation).toStdString()+"/tiles";
    QObject::connect(watcher,&QFutureWatcher<GridResult>::finished,&window,[&]{
        try {
            const auto r=watcher->result();
            map->setPixmap(QPixmap::fromImage(r.image).scaled(map->size(),Qt::KeepAspectRatio,Qt::SmoothTransformation));
            status->setText(QString("Loaded %1 | Cached %2 | Missing %3 | Errors %4").arg(r.loaded).arg(r.cached).arg(r.missing).arg(r.errors));
        } catch(...) {status->setText("Map load failed");}
        load->setEnabled(true);
    });
    QObject::connect(load,&QPushButton::clicked,&window,[&]{
        const bool demo=source->currentIndex()==0;
        const Provider p=demo?Provider{"synthetic-grid-v1","Original synthetic test grid","https://example.invalid/{z}/{x}/{y}.png",CachePolicy::LicensedPersistent,"OWN-SYNTHETIC"}
         :Provider{providerId->text().toStdString(),attribution->text().toStdString(),endpoint->text().toStdString(),
            permanent->isChecked()?CachePolicy::LicensedPersistent:CachePolicy::Disabled,license->text().toStdString()};
        if(!demo&&(p.attribution.empty()||p.id.empty()||(permanent->isChecked()&&p.offlineLicenseReference.empty()))) {
            status->setText("Supply provider identity, attribution and any offline authorization.");return;
        }
        const auto m=mode->currentIndex()==0?Mode::OnlineOnly:mode->currentIndex()==1?Mode::OnlineAndCache:Mode::OfflineOnly;
        const auto t=tileFromLatLon(lat->value(),lon->value(),zoom->value());
        credit->setText(QString::fromStdString(p.attribution));load->setEnabled(false);status->setText("Loading…");
        watcher->setFuture(QtConcurrent::run([p,t,m,path,demo]{return loadGrid(p,t,m,path,demo);}));
    });
    QObject::connect(&app,&QCoreApplication::aboutToQuit,&window,[&]{watcher->waitForFinished();});
    window.resize(860,850);window.show();return app.exec();
}
