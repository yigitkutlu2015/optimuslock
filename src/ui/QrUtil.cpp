#include "QrUtil.h"

#include "app/AppConfig.h"
#include "platform/Platform.h"

#include "qrcodegen.hpp"

#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>

namespace QrUtil {

QImage render(const QString& text, int pixelSize, int borderModules)
{
    const qrcodegen::QrCode qr = qrcodegen::QrCode::encodeText(
        text.toUtf8().constData(), qrcodegen::QrCode::Ecc::MEDIUM);

    const int modules = qr.getSize();
    const int total = modules + borderModules * 2;
    int scale = pixelSize / total;
    if (scale < 1)
        scale = 1;
    const int side = scale * total;

    QImage img(side, side, QImage::Format_RGB32);
    img.fill(Qt::white);

    QPainter p(&img);
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::black);
    for (int y = 0; y < modules; ++y) {
        for (int x = 0; x < modules; ++x) {
            if (qr.getModule(x, y))
                p.drawRect((x + borderModules) * scale, (y + borderModules) * scale,
                           scale, scale);
        }
    }
    p.end();
    return img;
}

QString enrollPayload(const AppConfig& cfg, const QString& deviceId)
{
    QJsonObject o;
    o.insert(QStringLiteral("t"), QStringLiteral("ol-enroll"));
    o.insert(QStringLiteral("v"), 1);
    o.insert(QStringLiteral("url"), cfg.normalizedUrl());
    o.insert(QStringLiteral("key"), cfg.supabaseAnonKey);
    o.insert(QStringLiteral("kk"), cfg.kurumKodu);
    o.insert(QStringLiteral("ka"), cfg.kurumAdi);
    o.insert(QStringLiteral("role"), cfg.role.isEmpty() ? QStringLiteral("student")
                                                        : cfg.role);
    o.insert(QStringLiteral("os"), Platform::osDescription());
    if (!deviceId.isEmpty())
        o.insert(QStringLiteral("did"), deviceId);
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}

} // namespace QrUtil
