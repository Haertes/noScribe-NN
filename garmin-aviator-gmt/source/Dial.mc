import Toybox.Graphics;
import Toybox.Lang;
import Toybox.Math;

//! Static dial: outer minute ring + inner 24h scale.
//! All dimensions are fractions of the dial radius r.
module Dial {

    // --- outer minute ring --------------------------------------------
    const RING_LINE      = 0.885;  // thin separating circle
    const MIN_TICK_IN    = 0.945;
    const MIN_TICK_OUT   = 0.980;
    const MIN_RECT_IN    = 0.905;
    const MIN_RECT_OUT   = 0.980;
    const MIN_RECT_HALFW = 0.014;
    const MIN_NUM_R      = 0.938;
    const MIN_NUM_H      = 0.052;

    // --- inner 24h scale ----------------------------------------------
    const H24_NUM_R      = 0.808;
    const H24_NUM_H      = 0.072;
    const H24_STEM_OUT   = 0.766;
    const MARK_OUT       = 0.715;  // outer edge of circles / rectangles
    const CIRCLE_R       = 0.040;
    const RECT_SIDE_IN   = 0.665;  // 06 / 18: narrow, upright
    const RECT_SIDE_HALFW = 0.056;
    const RECT_12_IN     = 0.635;  // 12: wide, lying
    const RECT_12_HALFW  = 0.112;
    const TRI_BASE       = 0.758;  // 24: triangle pointing down
    const TRI_TIP        = 0.600;
    const TRI_HALFW      = 0.074;
    const TICK_ODD_IN    = 0.778;  // odd hours
    const TICK_ODD_OUT   = 0.830;
    const TICK_HALF_IN   = 0.790;  // half hours
    const TICK_HALF_OUT  = 0.818;

    //! Full dial (active mode). Drawn once into a BufferedBitmap.
    function drawStatic(dc, cx, cy, r) {
        var thin = Geo.pen(r, 0.006, 1);
        var mid = Geo.pen(r, 0.011, 1);
        var thick = Geo.pen(r, 0.016, 2);

        // separating ring line
        dc.setColor(Colors.DIM, Graphics.COLOR_TRANSPARENT);
        dc.setPenWidth(thin);
        dc.drawCircle(Geo.rnd(cx), Geo.rnd(cy), Geo.rnd(r * RING_LINE));

        dc.setColor(Colors.FG, Graphics.COLOR_TRANSPARENT);

        // outer minute ring
        for (var i = 0; i < 60; i++) {
            var ang = i * Geo.TWO_PI / 60.0;
            if (i % 10 == 0) {
                dc.setPenWidth(mid);
                var label = (i == 0) ? "60" : i.toString();
                StrokeFont.drawRadial(dc, cx, cy, ang, r * MIN_NUM_R, r * MIN_NUM_H, label);
            } else if (i % 5 == 0) {
                dc.setPenWidth(mid);
                Geo.radialRect(dc, cx, cy, ang, r * MIN_RECT_IN, r * MIN_RECT_OUT, r * MIN_RECT_HALFW);
            } else {
                dc.setPenWidth(thin);
                Geo.radialLine(dc, cx, cy, ang, r * MIN_TICK_IN, r * MIN_TICK_OUT);
            }
        }

        // inner 24h scale, 48 half-hour steps
        for (var k = 0; k < 48; k++) {
            var a24 = k * Geo.TWO_PI / 48.0;
            if (k % 4 == 0) {
                drawHourIndex(dc, cx, cy, r, k / 2, mid, thick, true);
            } else if (k % 2 == 0) {
                dc.setPenWidth(mid);
                Geo.radialLine(dc, cx, cy, a24, r * TICK_ODD_IN, r * TICK_ODD_OUT);
            } else {
                dc.setPenWidth(thin);
                Geo.radialLine(dc, cx, cy, a24, r * TICK_HALF_IN, r * TICK_HALF_OUT);
            }
        }
    }

    //! Reduced dial for always-on on AMOLED: outlines only, few lit pixels.
    //! Drawn directly (with pixel shift) once per minute.
    function drawReduced(dc, cx, cy, r) {
        dc.setColor(Colors.AOD, Graphics.COLOR_TRANSPARENT);
        dc.setPenWidth(1);
        for (var i = 0; i < 12; i++) {
            var ang = i * Geo.TWO_PI / 12.0;
            Geo.radialRect(dc, cx, cy, ang, r * MIN_RECT_IN, r * MIN_RECT_OUT, r * MIN_RECT_HALFW);
        }
        for (var h = 0; h < 24; h += 2) {
            drawHourIndex(dc, cx, cy, r, h, 1, 1, false);
        }
    }

    //! Main index for an even hour h (0 = "24" at the top).
    function drawHourIndex(dc, cx, cy, r, h, numPen, markPen, withLabel) {
        var ang = h * Geo.TWO_PI / 24.0;

        if (withLabel) {
            dc.setPenWidth(numPen);
            var label = (h == 0) ? "24" : h.format("%02d");
            StrokeFont.drawRadial(dc, cx, cy, ang, r * H24_NUM_R, r * H24_NUM_H, label);
        }

        dc.setPenWidth(markPen);
        if (h == 0) {
            // big triangle pointing to the centre
            Geo.polyline(dc, [
                Geo.pt(cx, cy, ang, r * TRI_BASE, -r * TRI_HALFW),
                Geo.pt(cx, cy, ang, r * TRI_BASE,  r * TRI_HALFW),
                Geo.pt(cx, cy, ang, r * TRI_TIP, 0)
            ], true);
            return;
        }

        // short stem from the numeral to the marker
        dc.setPenWidth(numPen);
        Geo.radialLine(dc, cx, cy, ang, r * MARK_OUT, r * H24_STEM_OUT);
        dc.setPenWidth(markPen);

        if (h == 6 || h == 18) {
            Geo.radialRect(dc, cx, cy, ang, r * RECT_SIDE_IN, r * MARK_OUT, r * RECT_SIDE_HALFW);
        } else if (h == 12) {
            Geo.radialRect(dc, cx, cy, ang, r * RECT_12_IN, r * MARK_OUT, r * RECT_12_HALFW);
        } else {
            var c = Geo.pt(cx, cy, ang, r * (MARK_OUT - CIRCLE_R), 0);
            dc.drawCircle(c[0], c[1], Geo.rnd(r * CIRCLE_R));
        }
    }
}
