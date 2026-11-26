import Toybox.Graphics;
import Toybox.Lang;
import Toybox.Math;

//! Hands: lance-shaped hour/minute hands, GMT triangle, seconds hand.
module Hands {

    // proportions along the hand (fraction of the hand length)
    const STEM_BACK  = -0.06;
    const BLADE_START = 0.16;
    const JOINT      = 0.52;
    const TIP_BASE   = 0.84;
    const STEM_WIDTH = 0.32;  // fraction of the blade width

    //! Lance / sword hand: pointed front, split by a dark joint into two
    //! "luminous" segments. outlineOnly = always-on rendering (no fills).
    function drawLance(dc, cx, cy, ang, len, width, r, outlineOnly, color) {
        var w2 = width / 2.0;
        var s0 = len * BLADE_START;
        var sj = len * JOINT;
        var sT = len * TIP_BASE;
        var g2 = r * 0.012;   // half width of the joint gap
        var sl = w2 * 0.25;   // slant of the joint
        var ws = w2 * STEM_WIDTH;

        var stem = [
            Geo.pt(cx, cy, ang, len * STEM_BACK, -ws),
            Geo.pt(cx, cy, ang, s0 + w2 * 0.2, -ws),
            Geo.pt(cx, cy, ang, s0 + w2 * 0.2,  ws),
            Geo.pt(cx, cy, ang, len * STEM_BACK,  ws)
        ];
        var segA = [
            Geo.pt(cx, cy, ang, s0, -w2 * 0.55),
            Geo.pt(cx, cy, ang, s0 + w2 * 0.45, -w2),
            Geo.pt(cx, cy, ang, sj - g2 - sl, -w2),
            Geo.pt(cx, cy, ang, sj - g2 + sl,  w2),
            Geo.pt(cx, cy, ang, s0 + w2 * 0.45,  w2),
            Geo.pt(cx, cy, ang, s0,  w2 * 0.55)
        ];
        var segB = [
            Geo.pt(cx, cy, ang, sj + g2 - sl, -w2),
            Geo.pt(cx, cy, ang, sT, -w2),
            Geo.pt(cx, cy, ang, len, 0),
            Geo.pt(cx, cy, ang, sT,  w2),
            Geo.pt(cx, cy, ang, sj + g2 + sl,  w2)
        ];

        if (outlineOnly) {
            dc.setColor(color, Graphics.COLOR_TRANSPARENT);
            dc.setPenWidth(Geo.pen(r, 0.008, 1));
            Geo.polyline(dc, segA, true);
            Geo.polyline(dc, segB, true);
            Geo.radialLine(dc, cx, cy, ang, len * STEM_BACK, s0);
            return;
        }

        dc.setColor(color, Graphics.COLOR_TRANSPARENT);
        dc.fillPolygon(stem);
        dc.fillPolygon(segA);
        dc.fillPolygon(segB);

        // dark contour
        dc.setColor(Colors.OUTLINE, Graphics.COLOR_TRANSPARENT);
        dc.setPenWidth(Geo.pen(r, 0.008, 1));
        Geo.polyline(dc, segA, true);
        Geo.polyline(dc, segB, true);
    }

    //! GMT hand: triangle outline with a short stem, sitting at the inner
    //! edge of the 24h scale and pointing at the hour.
    function drawGmt(dc, cx, cy, ang, r, color, lowPower) {
        var p = lowPower ? Geo.pen(r, 0.008, 1) : Geo.pen(r, 0.016, 2);
        var base = r * 0.630;
        var tip = r * 0.735;
        var hw = r * 0.048;
        dc.setColor(color, Graphics.COLOR_TRANSPARENT);
        dc.setPenWidth(p);
        Geo.polyline(dc, [
            Geo.pt(cx, cy, ang, base, -hw),
            Geo.pt(cx, cy, ang, tip, 0),
            Geo.pt(cx, cy, ang, base,  hw)
        ], true);
        Geo.radialLine(dc, cx, cy, ang, r * 0.585, base);
    }

    //! Thin seconds hand with counterweight (active mode only).
    function drawSeconds(dc, cx, cy, ang, r, color) {
        dc.setColor(color, Graphics.COLOR_TRANSPARENT);
        dc.setPenWidth(Geo.pen(r, 0.008, 1));
        Geo.radialLine(dc, cx, cy, ang, -r * 0.16, r * 0.86);
        dc.setPenWidth(Geo.pen(r, 0.022, 3));
        Geo.radialLine(dc, cx, cy, ang, -r * 0.16, -r * 0.07);
    }

    //! Centre cap.
    function drawCap(dc, cx, cy, r, color, outlineOnly) {
        var x = Geo.rnd(cx);
        var y = Geo.rnd(cy);
        dc.setColor(color, Graphics.COLOR_TRANSPARENT);
        if (outlineOnly) {
            dc.setPenWidth(1);
            dc.drawCircle(x, y, Geo.rnd(r * 0.030));
            return;
        }
        dc.fillCircle(x, y, Geo.rnd(r * 0.034));
        dc.setColor(Colors.BG, Graphics.COLOR_TRANSPARENT);
        dc.fillCircle(x, y, Geo.rnd(r * 0.013));
    }
}
