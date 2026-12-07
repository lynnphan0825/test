#include "LoginImagePanel.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPainter>
#include <QCoreApplication>

namespace {

QString findImage(const QStringList& dirs, const QStringList& names) {
    const QStringList exts = {".png", ".jpg", ".jpeg", ".jfif"};
    for (const QString& d : dirs) {
        for (const QString& base : names) {
            for (const QString& ext : exts) {
                const QString p = d + "/" + base + ext;
                if (QFileInfo::exists(p)) return p;
            }
        }
    }
    return {};
}

QString resolveImagePath() {
    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList dirs = {
        appDir + "/images",
        appDir + "/../images",
        appDir + "/../../images",
    };
    const QStringList names = {
        "login",
        "login_bg",
        "background",
    };
    return findImage(dirs, names);
}
}

LoginImagePanel::LoginImagePanel(QWidget* parent) : QFrame(parent) {
    setObjectName("loginImagePanel");
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMinimumWidth(500);

    const QString path = resolveImagePath();
    if (!path.isEmpty()) {
        bgPixmap_.load(path);
        if (bgPixmap_.isNull()) {
            qWarning("LoginImagePanel: failed to load %s", qUtf8Printable(path));
        }
    }
}

void LoginImagePanel::paintEvent(QPaintEvent* e) {
    QFrame::paintEvent(e);
    QPainter p(this);

    if (!bgPixmap_.isNull()) {
        const QRect r = rect();
        const QPixmap scaled = bgPixmap_.scaled(r.size(), Qt::KeepAspectRatioByExpanding,
                                                 Qt::SmoothTransformation);
        const QPoint offset((r.width()  - scaled.width())  / 2,
                            (r.height() - scaled.height()) / 2);
        p.drawPixmap(offset, scaled);
    } else {
        QLinearGradient g(0, 0, width(), height());
        g.setColorAt(0.0, QColor(26, 41, 66));
        g.setColorAt(0.5, QColor(45, 90, 130));
        g.setColorAt(1.0, QColor(20, 60, 90));
        p.fillRect(rect(), g);
    }

    p.fillRect(rect(), QColor(0, 0, 0, 140));

    p.setPen(Qt::white);
    QFont f = p.font();
    f.setPointSize(48);
    f.setBold(true);
    p.setFont(f);
    p.drawText(rect(), Qt::AlignCenter, "Parrot AOI");
}