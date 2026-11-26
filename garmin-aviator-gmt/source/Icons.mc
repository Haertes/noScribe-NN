import Toybox.Graphics;
import Toybox.Lang;
import Toybox.Math;

//! Vector icons (outline style), scaled by "s" (approx. icon height).
module Icons {

    enum {
        WX_SUN,
        WX_PARTLY,
        WX_CLOUD,
        WX_RAIN,
        WX_SNOW,
        WX_STORM,
        WX_FOG
    }

    // ------------------------------------------------------------------
    // helpers
    // ------------------------------------------------------------------

    //! Poly line from relative coordinates (multiples of s) around (x, y).
    function rel(dc, x, y, s, coords, closed) {
        var pts = [];
        for (var i = 0; i < coords.size(); i += 2) {
            pts.add([Geo.rnd(x + coords[i] * s), Geo.rnd(y + coords[i + 1] * s)]);
        }
        Geo.polyline(dc, pts, closed);
    }

    //! Cloud outline. Drawn as a filled shape in fg, then the inner area is
    //! cleared with bg -> clean outline without inner overlap lines.
    function cloud(dc, x, y, s, fg, bg, p) {
        var c = [[-0.22, 0.08, 0.20], [0.05, -0.06, 0.28], [0.28, 0.10, 0.18]];
        dc.setColor(fg, Graphics.COLOR_TRANSPARENT);
        for (var i = 0; i < 3; i++) {
            dc.fillCircle(Geo.rnd(x + c[i][0] * s), Geo.rnd(y + c[i][1] * s), Geo.rnd(c[i][2] * s));
        }
        dc.fillRectangle(Geo.rnd(x - 0.22 * s), Geo.rnd(y + 0.08 * s), Geo.rnd(0.50 * s), Geo.rnd(0.20 * s));
        dc.setColor(bg, Graphics.COLOR_TRANSPARENT);
        for (var i = 0; i < 3; i++) {
            dc.fillCircle(Geo.rnd(x + c[i][0] * s), Geo.rnd(y + c[i][1] * s), Geo.rnd(c[i][2] * s) - p);
        }
        dc.fillRectangle(Geo.rnd(x - 0.22 * s), Geo.rnd(y + 0.08 * s), Geo.rnd(0.50 * s), Geo.rnd(0.20 * s) - p);
        dc.setColor(fg, Graphics.COLOR_TRANSPARENT);
    }

    function sun(dc, x, y, s, rad) {
        dc.drawCircle(Geo.rnd(x), Geo.rnd(y), Geo.rnd(rad * s));
        for (var i = 0; i < 8; i++) {
            Geo.radialLine(dc, x, y, i * Geo.TWO_PI / 8.0, rad * s * 1.45, rad * s * 1.95);
        }
    }

    // ------------------------------------------------------------------
    // weather
    // ------------------------------------------------------------------

    //! Map a Toybox.Weather condition code to one of the WX_* icons.
    function weatherKind(cond) {
        if (cond == null) { return WX_CLOUD; }
        if ([0, 23, 40].indexOf(cond) >= 0) { return WX_SUN; }                  // clear, mostly clear, fair
        if ([1, 22, 52].indexOf(cond) >= 0) { return WX_PARTLY; }               // partly cloudy/clear, thin clouds
        if ([6, 12, 28, 32, 36, 41, 42].indexOf(cond) >= 0) { return WX_STORM; }
        if ([4, 7, 10, 16, 17, 18, 19, 21, 34, 43, 44, 46, 47, 48, 50, 51].indexOf(cond) >= 0) { return WX_SNOW; }
        if ([3, 11, 13, 14, 15, 24, 25, 26, 27, 31, 45, 49].indexOf(cond) >= 0) { return WX_RAIN; }
        if ([8, 9, 29, 30, 33, 35, 37, 38, 39].indexOf(cond) >= 0) { return WX_FOG; }
        return WX_CLOUD;                                                        // cloudy, mostly cloudy, windy, unknown
    }

    function drawWeather(dc, kind, x, y, s, fg, bg, p) {
        dc.setColor(fg, Graphics.COLOR_TRANSPARENT);
        dc.setPenWidth(p);
        if (kind == WX_SUN) {
            sun(dc, x, y, s, 0.20);
        } else if (kind == WX_PARTLY) {
            sun(dc, x + 0.14 * s, y - 0.14 * s, s * 0.8, 0.20);
            cloud(dc, x - 0.06 * s, y + 0.08 * s, s * 0.85, fg, bg, p);
        } else if (kind == WX_FOG) {
            rel(dc, x, y, s, [-0.40, -0.18, 0.40, -0.18], false);
            rel(dc, x, y, s, [-0.30,  0.00, 0.45,  0.00], false);
            rel(dc, x, y, s, [-0.45,  0.18, 0.30,  0.18], false);
        } else if (kind == WX_RAIN || kind == WX_SNOW || kind == WX_STORM) {
            cloud(dc, x, y - 0.12 * s, s, fg, bg, p);
            if (kind == WX_RAIN) {
                for (var i = -1; i <= 1; i++) {
                    rel(dc, x + i * 0.2 * s, y, s, [0.04, 0.26, -0.04, 0.44], false);
                }
            } else if (kind == WX_SNOW) {
                for (var i = -1; i <= 1; i++) {
                    dc.fillCircle(Geo.rnd(x + i * 0.2 * s), Geo.rnd(y + 0.36 * s), Geo.rnd(0.045 * s) + 1);
                }
            } else {
                rel(dc, x, y, s, [0.06, 0.20, -0.06, 0.36, 0.06, 0.36, -0.04, 0.52], false);
            }
        } else {
            cloud(dc, x, y, s, fg, bg, p);
        }
    }

    // ------------------------------------------------------------------
    // data field icons
    // ------------------------------------------------------------------

    function drawField(dc, field, x, y, s, fg, bg, p, fraction, outlineOnly) {
        dc.setColor(fg, Graphics.COLOR_TRANSPARENT);
        dc.setPenWidth(p);
        if (field == Fields.BODY_BATTERY) {
            // upright battery with a bolt
            rel(dc, x, y, s, [-0.24, -0.38, 0.24, -0.38, 0.24, 0.48, -0.24, 0.48], true);
            rel(dc, x, y, s, [-0.10, -0.38, -0.10, -0.48, 0.10, -0.48, 0.10, -0.38], false);
            rel(dc, x, y, s, [0.07, -0.25, -0.09, 0.08, 0.09, 0.02, -0.07, 0.35], false);
        } else if (field == Fields.HEART_RATE) {
            heart(dc, x, y, s);
        } else if (field == Fields.STRESS) {
            dc.drawCircle(Geo.rnd(x), Geo.rnd(y), Geo.rnd(0.44 * s));
            rel(dc, x, y, s, [-0.30, 0.04, -0.14, 0.04, -0.06, -0.22, 0.06, 0.26, 0.15, 0.04, 0.30, 0.04], false);
        } else if (field == Fields.STEPS) {
            // two footprints
            var sole = [[-0.17, 0.02], [0.17, -0.14]];
            for (var i = 0; i < 2; i++) {
                var fx = Geo.rnd(x + sole[i][0] * s);
                var fy = Geo.rnd(y + sole[i][1] * s);
                dc.drawEllipse(fx, fy, Geo.rnd(0.12 * s), Geo.rnd(0.22 * s));
                dc.drawEllipse(fx, Geo.rnd(fy + 0.36 * s), Geo.rnd(0.09 * s), Geo.rnd(0.08 * s));
            }
        } else if (field == Fields.CALORIES) {
            rel(dc, x, y, s, [0.00, -0.50, 0.18, -0.25, 0.30, 0.00, 0.30, 0.22, 0.18, 0.40,
                               0.00, 0.47, -0.18, 0.40, -0.30, 0.22, -0.28, -0.02, -0.15, 0.08,
                               -0.12, -0.20], true);
        } else {
            // watch battery, horizontal with level
            rel(dc, x, y, s, [-0.42, -0.21, 0.36, -0.21, 0.36, 0.21, -0.42, 0.21], true);
            rel(dc, x, y, s, [0.36, -0.09, 0.46, -0.09, 0.46, 0.09, 0.36, 0.09], false);
            if (!outlineOnly && fraction != null && fraction > 0) {
                var inner = 0.64 * s * (fraction > 1.0 ? 1.0 : fraction);
                dc.fillRectangle(Geo.rnd(x - 0.34 * s), Geo.rnd(y - 0.13 * s), Geo.rnd(inner), Geo.rnd(0.26 * s) + 1);
            }
        }
    }

    //! Heart outline (classic parametric heart curve).
    function heart(dc, x, y, s) {
        var pts = [];
        var n = 24;
        var k = 0.5 / 17.0;
        for (var i = 0; i < n; i++) {
            var t = i * Geo.TWO_PI / n;
            var st = Math.sin(t);
            var hx = 16 * st * st * st;
            var hy = 13 * Math.cos(t) - 5 * Math.cos(2 * t) - 2 * Math.cos(3 * t) - Math.cos(4 * t);
            pts.add([Geo.rnd(x + hx * k * s), Geo.rnd(y - (hy + 2) * k * s)]);
        }
        Geo.polyline(dc, pts, true);
    }
}
