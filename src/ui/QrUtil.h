#pragma once

#include <QImage>
#include <QString>

class AppConfig;

// QR kod üretimi (Nayuki qrcodegen) ve OptimusLock cihaz kayıt (enroll) paketi.
//
// Paket, kurulum sihirbazındaki "Cihaz Ekle" adımındaki QR kodunun içeriğidir.
// Telefondaki OptimusLock Mobil uygulaması bu paketleri tarar; "did" alanı
// sihirbazın önceden ürettiği kayıt kimliğidir (telefon bu kimlikle cihazı
// Supabase'e kaydeder, sihirbaz kaydı bekler).
namespace QrUtil {

// Metni QR koduna çevirir. pixelSize kare kenarın piksel boyutudur.
QImage render(const QString& text, int pixelSize = 512, int borderModules = 4);

// Cihaz kayıt paketi (JSON, kompakt).
// deviceId boşsa "did" alanı yoktur — tarayan cihaz kendi kimliğini üretir.
// "os" alanı bilgisayarın işletim sistemidir (sihirbaz tarafında doldurulur).
QString enrollPayload(const AppConfig& cfg, const QString& deviceId);

} // namespace QrUtil
