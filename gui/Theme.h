#pragma once

#include <QColor>
#include <QFont>
#include <QString>

class QApplication;

namespace wl::theme {

inline QColor bgBase()        { return QColor(0x0A, 0x0B, 0x0D); }
inline QColor bgElevated()    { return QColor(0x10, 0x12, 0x16); }
inline QColor bgCard()        { return QColor(0x14, 0x17, 0x1C); }
inline QColor bgCardHover()   { return QColor(0x19, 0x1D, 0x24); }
inline QColor bgInset()       { return QColor(0x0D, 0x0F, 0x13); }

inline QColor hairline()      { return QColor(255, 255, 255, 15); }
inline QColor strokeStrong()  { return QColor(255, 255, 255, 31); }
inline QColor highlightTop()  { return QColor(255, 255, 255, 26); }

inline QColor textPrimary()   { return QColor(0xF5, 0xF6, 0xF8); }
inline QColor textSecondary() { return QColor(0xA3, 0xAA, 0xB5); }
inline QColor textTertiary()  { return QColor(0x6E, 0x76, 0x81); }

inline QColor accent()        { return QColor(0x0A, 0x84, 0xFF); }
inline QColor accentSoft()    { return QColor(10, 132, 255, 36); }
inline QColor success()       { return QColor(0x30, 0xD1, 0x58); }
inline QColor warning()       { return QColor(0xFF, 0x9F, 0x0A); }
inline QColor danger()        { return QColor(0xFF, 0x45, 0x3A); }
inline QColor info()          { return QColor(0x64, 0xD2, 0xFF); }
inline QColor idle()          { return QColor(0x8E, 0x8E, 0x93); }

inline int radiusChip()    { return 6; }
inline int radiusControl() { return 10; }
inline int radiusCard()    { return 14; }
inline int radiusHero()    { return 20; }

QFont uiFont(int pixelSize, QFont::Weight weight = QFont::Normal, bool display = false);
QFont monoFont(int pixelSize);

void apply(QApplication &app);
QString styleSheet();

}
