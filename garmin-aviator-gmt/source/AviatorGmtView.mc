import Toybox.Application;
import Toybox.Graphics;
import Toybox.Lang;
import Toybox.Math;
import Toybox.System;
import Toybox.Time;
import Toybox.Time.Gregorian;
import Toybox.WatchUi;

//! Aviation / GMT style analog watch face.
//! Static parts are rendered once into a BufferedBitmap; hands, gauges and
//! values are drawn on every update.
class AviatorGmtView extends WatchUi.WatchFace {

    // layout (relative to the radius _r)
    const HOUR_LEN = 0.52;
    const HOUR_W   = 0.085;
    const MIN_LEN  = 0.78;
    const MIN_W    = 0.072;
    const SUB_OFFSET = 0.40;   // distance of the sub-dials from the centre
    const SUB_R      = 0.19;   // sub-dial radius
    const GAUGE_TICKS = 27;
    const GAUGE_SWEEP = 270.0; // degrees, gap at the bottom

    private var _w = 0;
    private var _h = 0;
    private var _cx = 0.0;
    private var _cy = 0.0;
    private var _r = 0.0;

    private var _sleeping = false;
    private var _burnIn = false;   // AMOLED -> reduced always-on layout

    private var _bufRef = null;    // Graphics.BufferedBitmapReference (API 4+)
    private var _buf = null;       // Graphics.BufferedBitmap (older devices)
    private var _bufValid = false;

    private var _data;

    // settings
    private var _accent = 0xC0392B;
    private var _gmtMode = 0;
    private var _gmtOffset = 0.0;
    private var _leftField = Fields.BODY_BATTERY;
    private var _bottomField = Fields.HEART_RATE;
    private var _showSeconds = true;

    function initialize() {
        WatchFace.initialize();
        _data = new DataProvider();
        var ds = System.getDeviceSettings();
        if (ds has :requiresBurnInProtection) {
            _burnIn = ds.requiresBurnInProtection;
        }
        loadSettings();
    }

    // ------------------------------------------------------------------
    // settings
    // ------------------------------------------------------------------

    function loadSettings() {
        _accent = Colors.accent(prop("AccentColor", 0));
        _gmtMode = prop("GmtMode", 0);
        _gmtOffset = prop("GmtOffset", 0.0).toFloat();
        _leftField = prop("LeftField", Fields.BODY_BATTERY);
        _bottomField = prop("BottomField", Fields.HEART_RATE);
        _showSeconds = prop("ShowSeconds", true);
        _bufValid = false;
    }

    private function prop(key, def) {
        try {
            var v = Application.Properties.getValue(key);
            return (v == null) ? def : v;
        } catch (e) {
            return def;
        }
    }

    // ------------------------------------------------------------------
    // lifecycle
    // ------------------------------------------------------------------

    function onLayout(dc) {
        _w = dc.getWidth();
        _h = dc.getHeight();
        _cx = _w / 2.0;
        _cy = _h / 2.0;
        _r = (_w < _h ? _w : _h) / 2.0;
        _bufValid = false;
    }

    function onExitSleep() {
        _sleeping = false;
        WatchUi.requestUpdate();
    }

    function onEnterSleep() {
        _sleeping = true;
        WatchUi.requestUpdate();
    }

    // ------------------------------------------------------------------
    // drawing
    // ------------------------------------------------------------------

    function onUpdate(dc) {
        if (dc has :setAntiAlias) {
            dc.setAntiAlias(true);
        }
        var clock = System.getClockTime();
        var lowPower = _sleeping;
        var reduced = lowPower && _burnIn;
        var cx = _cx;
        var cy = _cy;
        var r = _r;

        dc.setColor(Colors.BG, Colors.BG);
        dc.clear();

        if (reduced) {
            // pixel shifting against burn-in: move everything a little each minute
            var s = Geo.pen(r, 0.012, 1);
            var idx = clock.min % 4;
            var dx = [0, s, 0, -s];
            var dy = [-s, 0, s, 0];
            cx += dx[idx];
            cy += dy[idx];
            Dial.drawReduced(dc, cx, cy, r);
        } else {
            var bmp = staticBitmap();
            if (bmp != null) {
                dc.drawBitmap(0, 0, bmp);
            } else {
                Dial.drawStatic(dc, cx, cy, r);
            }
        }

        var fg = reduced ? Colors.AOD : Colors.FG;

        drawWeather(dc, cx, cy, r, fg, reduced);
        drawSubDial(dc, cx - r * SUB_OFFSET, cy, r, _leftField, fg, reduced);
        drawSubDial(dc, cx, cy + r * SUB_OFFSET, r, _bottomField, fg, reduced);
        drawDate(dc, cx, cy, r, fg, reduced);

        // GMT hand (below the main hands)
        Hands.drawGmt(dc, cx, cy, gmtAngle(clock), r, _accent, reduced);

        // hour + minute hands
        var hourAng = ((clock.hour % 12) + clock.min / 60.0) / 12.0 * Geo.TWO_PI;
        var minAng = (clock.min + (lowPower ? 0 : clock.sec) / 60.0) / 60.0 * Geo.TWO_PI;
        Hands.drawLance(dc, cx, cy, hourAng, r * HOUR_LEN, r * HOUR_W, r, reduced, fg);
        Hands.drawLance(dc, cx, cy, minAng, r * MIN_LEN, r * MIN_W, r, reduced, fg);

        // seconds only in active (high power) mode
        if (!lowPower && _showSeconds) {
            Hands.drawSeconds(dc, cx, cy, clock.sec / 60.0 * Geo.TWO_PI, r, Colors.FG);
        }
        Hands.drawCap(dc, cx, cy, r, fg, reduced);
    }

    //! Returns the static dial bitmap, (re)rendering it when needed.
    private function staticBitmap() {
        var bmp = null;
        if (_bufRef != null) {
            bmp = _bufRef.get();          // may have been purged by the system
        } else if (_buf != null) {
            bmp = _buf;
        }

        if (bmp == null) {
            _bufValid = false;
            if (Graphics has :createBufferedBitmap) {
                // API 4+: allocated in the graphics pool, not the app heap
                _bufRef = Graphics.createBufferedBitmap({:width => _w, :height => _h});
                bmp = _bufRef.get();
            } else {
                // older devices: small palette keeps the memory footprint low
                _buf = new Graphics.BufferedBitmap({
                    :width => _w,
                    :height => _h,
                    :palette => [Colors.BG, Colors.FG, Colors.DIM]
                });
                bmp = _buf;
            }
        }
        if (bmp == null) {
            return null;
        }

        if (!_bufValid) {
            var bdc = bmp.getDc();
            if (bdc has :setAntiAlias) {
                bdc.setAntiAlias(true);
            }
            bdc.setColor(Colors.BG, Colors.BG);
            bdc.clear();
            Dial.drawStatic(bdc, _cx, _cy, _r);
            _bufValid = true;
        }
        return bmp;
    }

    //! Angle of the GMT hand on the 24h scale.
    private function gmtAngle(clock) {
        var h;
        if (_gmtMode == 1) {
            var utc = Gregorian.utcInfo(Time.now(), Time.FORMAT_SHORT);
            h = utc.hour + utc.min / 60.0 + _gmtOffset;
        } else {
            h = clock.hour + clock.min / 60.0;
        }
        while (h < 0) { h += 24.0; }
        while (h >= 24) { h -= 24.0; }
        return h / 24.0 * Geo.TWO_PI;
    }

    // ------------------------------------------------------------------
    // complications
    // ------------------------------------------------------------------

    //! Top: weather icon + temperature.
    private function drawWeather(dc, cx, cy, r, fg, reduced) {
        var wx = _data.getWeather();
        var p = reduced ? 1 : Geo.pen(r, 0.011, 1);
        Icons.drawWeather(dc, Icons.weatherKind(wx[1]), cx, cy - r * 0.43, r * 0.15, fg, Colors.BG, p);
        dc.setColor(fg, Graphics.COLOR_TRANSPARENT);
        var font = fitFont(dc, wx[0], r * 0.30, r * 0.17);
        dc.drawText(Geo.rnd(cx), Geo.rnd(cy - r * 0.27), font, wx[0],
                    Graphics.TEXT_JUSTIFY_CENTER | Graphics.TEXT_JUSTIFY_VCENTER);
    }

    //! Sub-dial: arc of ticks (filled = value), icon on top, value below.
    private function drawSubDial(dc, gx, gy, r, field, fg, reduced) {
        var val = _data.getField(field);
        var text = val[0];
        var frac = val[1];
        var rs = r * SUB_R;

        if (!reduced) {
            var filled = (frac == null) ? 0 : Math.round(frac * GAUGE_TICKS).toNumber();
            var thin = Geo.pen(r, 0.006, 1);
            var mid = Geo.pen(r, 0.012, 2);
            var start = -GAUGE_SWEEP / 2.0;
            var step = GAUGE_SWEEP / (GAUGE_TICKS - 1);
            for (var i = 0; i < GAUGE_TICKS; i++) {
                var a = Math.toRadians(start + i * step);
                if (i < filled) {
                    dc.setColor(fg, Graphics.COLOR_TRANSPARENT);
                    dc.setPenWidth(mid);
                    Geo.radialLine(dc, gx, gy, a, rs - r * 0.050, rs);
                } else {
                    dc.setColor(Colors.DIM, Graphics.COLOR_TRANSPARENT);
                    dc.setPenWidth(thin);
                    Geo.radialLine(dc, gx, gy, a, rs - r * 0.028, rs);
                }
            }
        }

        var p = reduced ? 1 : Geo.pen(r, 0.010, 1);
        Icons.drawField(dc, field, gx, gy - r * 0.070, r * 0.085, fg, Colors.BG, p, frac, reduced);

        dc.setColor(fg, Graphics.COLOR_TRANSPARENT);
        var font = fitFont(dc, text, r * 0.27, r * 0.19);
        dc.drawText(Geo.rnd(gx), Geo.rnd(gy + r * 0.055), font, text,
                    Graphics.TEXT_JUSTIFY_CENTER | Graphics.TEXT_JUSTIFY_VCENTER);
    }

    //! Right (3 o'clock): localized weekday + day, left of the 06 marker.
    private function drawDate(dc, cx, cy, r, fg, reduced) {
        var info = Gregorian.info(Time.now(), Time.FORMAT_MEDIUM);
        var text = info.day_of_week.toUpper() + " " + info.day.toString();
        var font = fitFont(dc, text, r * 0.50, r * 0.22);
        var x = Geo.rnd(cx + r * 0.625);
        var y = Geo.rnd(cy);
        var just = Graphics.TEXT_JUSTIFY_RIGHT | Graphics.TEXT_JUSTIFY_VCENTER;
        dc.setColor(fg, Graphics.COLOR_TRANSPARENT);
        dc.drawText(x, y, font, text, just);
        if (!reduced) {
            dc.drawText(x - 1, y, font, text, just);  // faux bold
        }
    }

    //! Largest system font that fits into maxW x maxH.
    private function fitFont(dc, text, maxW, maxH) {
        var fonts = [Graphics.FONT_MEDIUM, Graphics.FONT_SMALL, Graphics.FONT_TINY, Graphics.FONT_XTINY];
        for (var i = 0; i < fonts.size(); i++) {
            if (dc.getTextWidthInPixels(text, fonts[i]) <= maxW && dc.getFontHeight(fonts[i]) <= maxH) {
                return fonts[i];
            }
        }
        return Graphics.FONT_XTINY;
    }
}
