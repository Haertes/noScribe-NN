import Toybox.Graphics;
import Toybox.Lang;
import Toybox.Math;

//! Small vector "stroke" font for digits.
//! Bitmap fonts (.fnt) cannot be rotated on Connect IQ, but the scale
//! numerals have to be turned radially (foot towards the centre). Every
//! glyph is therefore a set of poly lines on a 20x20 grid which is scaled
//! and rotated freely - crisp on every resolution, no font files needed.
module StrokeFont {

    const GRID = 20.0;
    const WIDTH_RATIO = 0.58;  // glyph width / glyph height
    const GAP_RATIO = 0.22;    // letter spacing / glyph height

    //! Poly lines for one digit (flat [x0, y0, x1, y1, ...] arrays, y down).
    function glyph(digit) {
        switch (digit) {
            case 0: return [[4,0, 16,0, 20,3, 20,17, 16,20, 4,20, 0,17, 0,3, 4,0]];
            case 1: return [[5,4, 12,0, 12,20]];
            case 2: return [[0,3, 4,0, 16,0, 20,3, 20,8, 0,20, 20,20]];
            case 3: return [[0,2, 3,0, 16,0, 20,3, 20,7, 16,10, 7,10],
                            [16,10, 20,13, 20,17, 16,20, 3,20, 0,18]];
            case 4: return [[15,20, 15,0, 0,14, 20,14]];
            case 5: return [[20,0, 2,0, 0,9, 15,8, 20,11, 20,17, 16,20, 3,20, 0,18]];
            case 6: return [[18,1, 15,0, 5,0, 0,4, 0,17, 4,20, 16,20, 20,17, 20,12, 16,9, 4,9, 0,12]];
            case 7: return [[0,0, 20,0, 7,20]];
            case 8: return [[4,0, 16,0, 19,3, 19,6, 16,9, 4,9, 1,6, 1,3, 4,0],
                            [4,9, 16,9, 20,12, 20,17, 16,20, 4,20, 0,17, 0,12, 4,9]];
            case 9: return [[2,19, 5,20, 15,20, 20,16, 20,3, 16,0, 4,0, 0,3, 0,8, 4,11, 16,11, 20,8]];
        }
        return [];
    }

    //! Draw a digit string centred at distance rCenter from (cx, cy) in
    //! direction ang. The text baseline is tangential and the top of the
    //! digits points outwards (foot towards the centre).
    //! With rCenter = 0 and ang = 0 this draws plain upright text at (cx, cy).
    function drawRadial(dc, cx, cy, ang, rCenter, h, text) {
        var chars = text.toCharArray();
        var cnt = chars.size();
        var gw = h * WIDTH_RATIO;
        var gap = h * GAP_RATIO;
        var total = cnt * gw + (cnt - 1) * gap;
        var s = Math.sin(ang);
        var c = Math.cos(ang);
        var ox = cx + rCenter * s;
        var oy = cy - rCenter * c;

        for (var i = 0; i < cnt; i++) {
            var digit = chars[i].toNumber() - 48;  // '0' == 48
            if (digit < 0 || digit > 9) {
                continue;
            }
            var x0 = -total / 2.0 + i * (gw + gap);
            var strokes = glyph(digit);
            for (var k = 0; k < strokes.size(); k++) {
                var p = strokes[k];
                var px = 0;
                var py = 0;
                for (var j = 0; j < p.size(); j += 2) {
                    var lx = x0 + p[j] / GRID * gw;
                    var ly = -h / 2.0 + p[j + 1] / GRID * h;
                    // right = (c, s), down = (-s, c)
                    var x = Geo.rnd(ox + lx * c - ly * s);
                    var y = Geo.rnd(oy + lx * s + ly * c);
                    if (j > 0) {
                        dc.drawLine(px, py, x, y);
                    }
                    px = x;
                    py = y;
                }
            }
        }
    }
}
