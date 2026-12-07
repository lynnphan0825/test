#include "LoginImagePanel.h"

#include <QFile>
#include <QFileInfo>
#include <QPainter>
#include <QCoreApplication>

namespace {
QString resolveImagePath() {
    const QStringList candidates = {
        QCoreApplication::applicationDirPath() + "/images/login_bg.jfif",
        QCoreApplication::applicationDirPath() + "/images/login_bg.jpg",
        QCoreApplication::applicationDirPath() + "/images/login_bg.png",
        QCoreApplication::applicationDirPath() + "/../images/login_bg.jfif",
        QCoreApplication::applicationDirPath() + "/../images/login_bg.jpg",
        QCoreApplication::applicationDirPath() + "/../images/login_bg.png",
    };
    for (const QString& p : candidates) {
        if (QFileInfo::exists(p)) return p;
    }
    return {};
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
