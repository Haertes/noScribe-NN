import Toybox.Graphics;
import Toybox.Lang;
import Toybox.Math;

//! Colors used by the watch face.
module Colors {
    const BG      = 0x05080C;  // almost black background
    const FG      = 0xE6E6E6;  // white / light grey elements
    const DIM     = 0x4A5058;  // inactive gauge ticks, ring line
    const OUTLINE = 0x0B0F14;  // dark contour of the hands
    const AOD     = 0x9C9C9C;  // dimmed foreground for always-on (AMOLED)

    //! Accent colors selectable in the settings (index = AccentColor property).
    function accent(index) {
        var list = [0xC0392B, 0xE67E22, 0xF1C40F, 0x27AE60, 0x2E86DE, 0xE6E6E6];
        if (index == null || index < 0 || index >= list.size()) {
            return list[0];
        }
        return list[index];
    }
}

//! Polar geometry helpers.
//! Angles are radians, 0 = 12 o'clock, increasing clockwise.
//! "along" = distance from the centre in direction of the angle,
//! "across" = offset perpendicular to it (positive = clockwise side).
module Geo {
    const TWO_PI = 6.283185307179586;

    //! Round to the nearest integer pixel.
    function rnd(v) {
        return Math.round(v).toNumber();
    }

    //! Pen width relative to the radius, never thinner than minPx.
    function pen(r, factor, minPx) {
        var p = rnd(r * factor);
        return p < minPx ? minPx : p;
    }

    //! Screen point for a local (along, across) coordinate.
    function pt(cx, cy, ang, along, across) {
        var s = Math.sin(ang);
        var c = Math.cos(ang);
        return [rnd(cx + along * s + across * c), rnd(cy - along * c + across * s)];
    }

    //! Radial line between two distances from the centre.
    function radialLine(dc, cx, cy, ang, r1, r2) {
        var s = Math.sin(ang);
        var c = Math.cos(ang);
        dc.drawLine(rnd(cx + r1 * s), rnd(cy - r1 * c), rnd(cx + r2 * s), rnd(cy - r2 * c));
    }

    //! Draw a poly line through an array of [x, y] points.
    function polyline(dc, pts, closed) {
        var n = pts.size();
        for (var i = 0; i < n - 1; i++) {
            dc.drawLine(pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1]);
        }
        if (closed && n > 2) {
            dc.drawLine(pts[n - 1][0], pts[n - 1][1], pts[0][0], pts[0][1]);
        }
    }

    //! Outline of a rectangle that is aligned with the radius at angle ang.
    //! Spans [a1, a2] along the radius and +-halfW across it.
    function radialRect(dc, cx, cy, ang, a1, a2, halfW) {
        polyline(dc, [
            pt(cx, cy, ang, a1, -halfW),
            pt(cx, cy, ang, a2, -halfW),
            pt(cx, cy, ang, a2,  halfW),
            pt(cx, cy, ang, a1,  halfW)
        ], true);
    }
}
