// =====================================================================
//  SARANDIP office case v3.4-touch (2026-12-01) = v3.3 + capacitive touch controls (see TOUCH section):
//    - volume slider band "-  <->  +" debossed on the front wall above the grille, with an inner copper-tape pocket
//      (two complementary copper triangles -> GPIO1 / GPIO2, ratiometric read; slider firmware not written yet)
//    - microphone touch pad in the centre of the top cap: shallow dish (or thin ring) + mic glyph, upright when read
//      from the front (-Y); copper-tape annulus pocket under the cap -> GPIO14 / TOUCH14 (supported by the firmware)
//    - carrier: one 4 mm wire hole for the pad wire.  TOUCH_ON = false gives back v3.3 exactly.
//  Previous header (v3.3):
//  SARANDIP generic v3.3 (2026-11-10: only change = reinforced board side fences, see fence_reinf) - from 2026-10-31 = v2 production design (charcoal, halo ring top light) + debossed "Capture Serendipity" on the side.
//  NO "W", NO brand anywhere (logo2d removed from side_text). Derived from 3d/v2/sarandip_v2.scad.
//  was: SARANDIP v2 - halo ring top light, charcoal enclosure, no logo/text (from office cylinder)  |  ESP32-S3 voice device enclosure  |  v3.2 (continuous wall, small USB-C hole)
//  part = "all" | "body" | "diffuser" | "carrier" | "base" | "clamp" | "cap" | "exploded"   (MIC_STYLE = "dish" | "ring")
//         | "all_parts" | "dummies" | "usb_closeup" | "cradle" | "hit_*" (collision tests)
// =====================================================================
part = "all";
$fn = 96;

// ---------- Envelope ----------
D        = 120;    // outer diameter
H        = 70;     // total height (base + body)  v3: 55 -> 70 for Dupont clearance
WALL     = 2.2;    // side wall
TT       = 3.0;    // top thickness (= diffuser face thickness)
BT       = 3.0;    // base plate thickness
CHAMF    = 2.0;    // top outer chamfer
CLR      = 0.2;    // fit clearance

// ---------- W logo ----------
W_W      = 74;     // NO-LOGO: light-bar total length (was W width 78)
W_H      = 46;     // W height
W_S      = 13;     // stroke width (>= LED strip 10 mm + margin)
W_MID    = 6;      // y of the middle peak
W_OFF_Y  = 5;      // W shifted toward +y (back) to clear a 22 mm deep speaker
LIP_W    = 2.0;    // diffuser lip overhang
LIP_T    = 1.6;    // diffuser lip thickness

// ---------- LED carrier ----------
C_WALL   = 2.2;    // opaque wall around the light bar channel
C_FLOOR  = 2.0;
C_DEPTH  = 11.0;   // floor -> diffuser lip (strip ~2 mm => ~9 mm LED->diffuser)
// v2 HALO RING: inset circular light ring on the top face.
RC       = 29;     // ring centreline radius (inside the mics at r=51.6, clear of mic frames r>=40.4)
CH_W     = 13;     // LED channel width (>= 10 mm WS2812B strip / 24-LED ring PCB 52-66 mm + margin)
WIN      = 5;      // visible halo width on the top face (diffuser), narrower than the channel
TAB_R    = 43;     // carrier screw tabs outside the ring
TAB_ANG  = [30, 150, 270];   // clear of base bosses (90/210/330) and mic frames (~-55/-125 deg)
C_TABS   = [for (a=TAB_ANG) [TAB_R*cos(a), TAB_R*sin(a)]];
C_TABJ   = [for (a=TAB_ANG) [36*cos(a), 36*sin(a)]];
CAP_POST = 8;      // centre cap post (self-tap M3 from below through the carrier floor)

// ---------- Mics (INMP441) ----------
MIC_X    = 30;     // +/- => 60 mm spacing
MIC_Y    = -42;
MIC_HOLE = 1.6;
MIC_PCB  = [14.2, 12.2];  // module 14x12 + clearance
MIC_FR_H = 5;
GASKET_D = 8; GASKET_T = 1.0;

// ---------- Speaker 40 mm ----------
SPK_D    = 41.6;  SPK_RIM = 3.4;  SPK_OPEN = 34; SPK_REAR = 37;   // fits 40-41 mm OD frames
SPK_DEPTH= 22;    // max speaker depth behind the front face (clearance checked)
SPK_Y    = -51;   SPK_Z = 25;     // cradle front face y, speaker centre z (world)
GR_HOLE  = 4.2;   GR_PITCH = 6.0; GR_ANG = 26; GR_ROWS = 5;

// ---------- ESP32-S3-DevKitC-1 N16R8 (MakerHero, USB-C version) ----------
// Espressif DevKitC-1 v1.1 drawing: PCB 25.40 x 62.86 x 1.6 mm, module antenna
// overhangs the far end (~69 mm overall). Both USB ports sit on the short edge:
// J2 'UART'(COM) and J4 'USB'(native) at +/-6.7 mm from the board centreline.
// NOTE: the original Espressif board uses Micro-USB; the MakerHero N16R8 clone
// uses USB-C receptacles in the same positions. Seen from above with USB end at +X,
// COM is at -Y.  ** Measure USB_Y, USB_PROTR and USB_ZC on the real board. **
ESP_LEN  = 62.86;  ESP_WID = 25.4;  ESP_T = 1.6;
ESP_END_X= 52;     // x of the USB end of the PCB (v2: 55; moved in for a deeper port)
ESP_PINS = 11.43;  // header pin rows at +/-(12.7-1.27)
HDR_X0   = ESP_END_X-60.5; HDR_X1 = ESP_END_X-4.5;  // header extent along x
// vertical stack (worst case: Dupont female housings on pins BELOW and ABOVE)
HDR_PL   = 2.5;    // header plastic
DUP_L    = 14.0;   // Dupont female housing length
WIRE_BEND= 7.0;    // wire exit + bend radius allowance (26-28 AWG)
ESP_RAIL = HDR_PL + DUP_L + WIRE_BEND;  // 23.5: PCB underside above base floor
ZP       = 3 + ESP_RAIL;                // world z of PCB underside (BT=3)
MOD_T    = 3.2;    // WROOM module shield height
MOD_X0   = ESP_END_X-69; MOD_W = 18;
// USB-C receptacle (USB-IF: 8.94 x 3.26 mm), plug overmold ~12 x 6.5 mm
USB_Y    = -6.7;   // COM (UART) port centre
USB_RW   = 8.94; USB_RH = 3.26; USB_RL = 7.35;
USB_PROTR= 1.0;    // receptacle mouth past PCB edge (typ. 0.6-1.3 mm, MEASURE)
USB_ZC   = ZP + ESP_T + USB_RH/2;       // connector centreline (top-mount)
USB_TOL  = 0.25;   // per side clearance in the tight slot
OM_W     = 12.0; OM_H = 6.5; OM_TOL = 0.3;  // overmold + clearance per side
BH_GAP   = 0.2;    // PCB edge -> bulkhead (front stop)
BH_X0    = ESP_END_X + BH_GAP;          // bulkhead inner face
SLOT_T   = 1.0;    // thickness of the tight frame (mouth sits ~0.3 behind recess floor)
FUN_CH   = 1.2;    // funnel chamfer at the outer face
BH_Y     = [-18.2, 2.0];                // bulkhead extent (stays clear of native USB at +2.23)
BH_ZT    = USB_ZC + OM_H/2 + 4;         // bulkhead top
// clamp bar (rear, over the module shield - no components, no pins)
CL_X     = HDR_X0 - 0.4 - 4.6/2;        // bar centre x: over module root, 0.4 clear of first Dupont housing
CL_BW    = 4.6;    // bar width along x (stays 0.4 clear of first Dupont housing)
CL_T     = 4.0;    // bar thickness
CL_PAD   = 1.0;    // EVA/silicone pad 1 mm under the bar (compresses ~0.4)
CL_ZB    = ZP + ESP_T + MOD_T + CL_PAD - 0.4; // bar underside
CL_PY    = 19;     // post y (+/-), outside the Dupont envelope
CL_PD    = 9.5;
// ---------- MAX98357A ----------
AMP      = [18.9, 17.9];   // MAX98357A 18.5 x 17.5 + 0.4
AMP_POS  = [-34, 18];

// ---------- Mute slide switch (SS12D00-type) ----------
// SS12D10: body 8.5 x 3.6 x 3.5, lever ~4 mm, 3 pins 2.54 mm, optional tabs
SW_BODY  = [8.8, 3.8, 3.8];  // along wall (y), depth (x), height (z)
SW_PINH  = 4;                // body raised for the pins
SW_SLOT  = [5.6, 2.6];       // lever window (travel + lever)
SW_TAB   = 13.2;             // tab span slot (if your switch has tabs)
SW_Z     = 3 + SW_PINH + 3.8/2; // slot centre z (world) = BT + pins + body/2

// ---------- Screws ----------
// Brass M3 inserts OD 5.7 x 4.6; screws M3x8 countersunk 90 deg (head ~6)
// screw: 8 - BT(3) = 5 mm into insert/boss -> hole depth 5.5 leaves 0.5 mm
BOSS_R   = 53; BOSS_D = 9.5; INSERT_D = 5.1; INSERT_L = 5.5;
CSK_D    = 6.4;  // countersink top diameter
BOSS_ANG = [90, 210, 330];
SELF_TAP = 2.6;            // M3 self-tapping into carrier bosses
FOOT_D   = 10.6; FOOT_T = 1.0; FOOT_R = 46;   // 10 x 3 mm EVA feet


// ---------- v3.1: debossed side text (baixo relevo wrapped on the cylinder) ----------
TXT_ON    = true;    // generic: only the "Capture Serendipity" tagline (no brand logo)
TXT_DEPTH = 0.9;                 // recess depth -> wall left 2.2-0.9 = 1.3 mm (>= 1.2)
TXT_SLICE = 0.6;                 // arc slice width for wrapping (mm along circumference)
F_LOGO    = "Poppins:style=ExtraBold";
F_SCRIPT  = "Pacifico:style=Regular";
// (no wordmark on the -X side in this variant)
TAG_ANG   = 0;                                     // tagline on +X side, above the USB port
TAG_S     = 7.0;  TAG_BIG = 11.0;                  // "Capture" / "Serendipity" (same artwork as office case v4.1)
TAG_Z1    = 59.0; TAG_Z2  = 45.0; TAG_DX1 = -12;   // baselines; "Capture" staggered left

R   = D/2;  RI = R - WALL;
ZTI = H - TT;                         // underside of top
ZCT = ZTI - LIP_T;                    // carrier top
ZCB = ZCT - C_DEPTH - C_FLOOR;        // carrier bottom
eps = 0.01;

// ===================== 2D W =====================
// NO-LOGO variant: the light bar light window is replaced by a single soft horizontal
// light bar (stadium shape, W_W long x W_S wide) on the same axis/offset.
// v2: W2d() is now the LED CHANNEL annulus (RC +/- CH_W/2); ring2d(r0,r1) helper.
module ring2d(r0, r1) { difference() { circle(r=r1, $fn=192); circle(r=r0, $fn=192); } }
module W2d() { ring2d(RC-CH_W/2, RC+CH_W/2); }
function wpts() = [[RC,0]];

// ===================== v3.1 SIDE TEXT =====================
// 2D artwork in (u = arc length along the wall, z = height), centred on u = 0.
module tag2d() {
    translate([TAG_DX1, TAG_Z1]) text("Capture", size=TAG_S, font=F_SCRIPT, halign="center");
    translate([0, TAG_Z2]) text("Serendipity", size=TAG_BIG, font=F_SCRIPT, halign="center");
}
// wrap: each TXT_SLICE-wide strip of the artwork becomes a radial prism at its own angle
module wrap_cut(ang, halfw) {
    n = ceil(2*halfw/TXT_SLICE);
    for (i=[0:n-1]) let(u = -halfw + (i+0.5)*TXT_SLICE)
        rotate([0,0, ang + u/R*180/PI]) translate([R-TXT_DEPTH,0,0]) rotate([90,0,90])
            linear_extrude(TXT_DEPTH+1.5)
                intersection() { translate([-u,0]) children(); translate([-TXT_SLICE/2-0.02, -1]) square([TXT_SLICE+0.04, H+2]); }
}
module side_text() {
    // generic: no logo2d() (the brand wordmark is never cut)
    wrap_cut(TAG_ANG, 42) tag2d();
}

// ===================== v3.4-touch: capacitive touch controls =====================
// All markings are DEBOSSED (the body prints top-down; the cap prints face-down).
// Outside: groove T_GROOVE deep (finger guide), icons T_ICON deeper (paint / dark PLA inlay optional).
// Inside : copper-tape pockets (open to the cavity, never through) thin the PLA over the pads to ~1.6 mm.
TOUCH_ON    = true;
T_GROOVE    = 0.5;    // slider groove
T_ICON      = 0.3;    // icons go this much deeper than the groove / dish
T_DISH      = 0.4;    // mic dish depth on the cap
T_PK_WALL   = 0.6;    // inner pocket depth in the 2.2 mm wall -> 1.6 mm left
T_PK_TOP    = 1.4;    // inner pocket depth in the 3.0 mm cap  -> 1.6 mm left
B_TH0       = -90;    // slider centre angle (front = -Y, the speaker-grille side)
B_ZC        = 52;     // slider centre height (grille top ~34, top underside 67, chamfer starts 68)
B_HALF      = 26;     // arc half length between the end-cap centres (mm along the wall)
B_H         = 7.6;    // groove width (z)
B_PK_H      = B_H + 1.0;     // pocket height
B_TAIL_U    = 22;     // tape-tail channels hang down from the pocket at u = +/-B_TAIL_U
B_TAIL_W    = 3.0;  B_TAIL_L = 8;
MIC_DISH_R  = 13;     // dish D26 on the cap (cap visible disc D52.6)
MIC_PAD_R   = 12;     // copper annulus outer radius (under the cap)
MIC_PAD_R0  = 5.8;    // annulus inner radius: the cap screw post (r 4) stays solid
MIC_WIRE_Y  = 9;      // wire hole in the carrier floor at (0, MIC_WIRE_Y), under the annulus
MIC_WIRE_D  = 4.0;
MIC_STYLE   = "dish"; // "dish" = full shallow dish (a ~26 mm bridge in the first 0.4 mm when printed face-down) | "ring" = 0.9 mm ring outline (recommended)
MIC_RING_W  = 0.9;
MIC_GLYPH_ROT = 0;    // glyph up = +Y: upright when read from the front (-Y), the side with the slider and grille
CAP_SKIN    = TOUCH_ON ? 2.0 : 0.8;   // plastic left over the cap screw hole (2.0 keeps >= 1.3 mm under the glyph)
function ang_u(u) = B_TH0 + u/R*180/PI;
module wall_stadium(uh, zc, h, r0, r1) {
    rotate([0,0,ang_u(-uh)]) rotate_extrude(angle=ang_u(uh)-ang_u(-uh), $fn=360) translate([r0, zc-h/2]) square([r1-r0, h]);
    for (s=[-1,1]) intersection() {
        rotate_extrude($fn=360) translate([r0, zc-h/2]) square([r1-r0, h]);
        rotate([0,0,ang_u(s*uh)]) translate([r0-1, 0, zc]) rotate([0,90,0]) cylinder(r=h/2, h=r1-r0+2, $fn=48);
    }
}
module wall_art(u, zc, Rb) rotate([0,0,ang_u(u)]) translate([Rb,0,zc]) rotate([90,0,90]) linear_extrude(R+1.5-Rb) children();
module icon_minus() square([4.8,1.5], center=true);
module icon_plus()  { square([4.8,1.5], center=true); square([1.5,4.8], center=true); }
module arrow_head(dir) polygon(dir>0 ? [[1.6,0],[-1.6,2.0],[-1.6,-2.0]] : [[-1.6,0],[1.6,2.0],[1.6,-2.0]]);
module mic_glyph() translate([0,-0.6]) {   // capsule + U holder + stem + base, ~11.4 x 12.8 mm, up = +Y
    hull() { translate([0,5.0]) circle(r=2.2,$fn=32); translate([0,2.2]) circle(r=2.2,$fn=32); }
    intersection() { difference() { translate([0,3.6]) circle(r=5.7,$fn=64); translate([0,3.6]) circle(r=4.4,$fn=64); } translate([-9,-9]) square([18,12.6]); }
    translate([-0.65,-4.6]) square([1.3,2.6]);
    translate([-3.3,-5.9]) square([6.6,1.3]);
}
module slider_icons() {
    wall_art(-20.5, B_ZC, R-T_GROOVE-T_ICON) icon_minus();
    wall_art( 20.5, B_ZC, R-T_GROOVE-T_ICON) icon_plus();
    rotate([0,0,ang_u(-9.3)]) rotate_extrude(angle=ang_u(9.3)-ang_u(-9.3), $fn=360) translate([R-T_GROOVE-T_ICON, B_ZC-0.6]) square([T_ICON+T_GROOVE+1, 1.2]);
    wall_art( 10.9, B_ZC, R-T_GROOVE-T_ICON) arrow_head( 1);
    wall_art(-10.9, B_ZC, R-T_GROOVE-T_ICON) arrow_head(-1);
}
module touch_outer() { wall_stadium(B_HALF, B_ZC, B_H, R-T_GROOVE, R+1); slider_icons(); }
module touch_inner() {
    wall_stadium(B_HALF, B_ZC, B_PK_H, RI-1, RI+T_PK_WALL);
    for (s=[-1,1]) rotate([0,0,ang_u(s*B_TAIL_U)]) translate([RI-1, -B_TAIL_W/2, B_ZC-B_PK_H/2-B_TAIL_L]) cube([1+T_PK_WALL, B_TAIL_W, B_TAIL_L+1]);
}
module touch_cuts() { touch_outer(); touch_inner(); }
// cap-local coordinates (underside z = 0, top face z = TT)
module cap_touch_cuts() {
    translate([0,0,TT-T_DISH]) difference() {
        cylinder(r=MIC_DISH_R, h=T_DISH+1, $fn=96);
        if (MIC_STYLE=="ring") translate([0,0,-1]) cylinder(r=MIC_DISH_R-MIC_RING_W, h=T_DISH+3, $fn=96);
    }
    translate([0,0,TT-T_DISH-T_ICON]) linear_extrude(T_DISH+T_ICON+1) rotate([0,0,MIC_GLYPH_ROT]) mic_glyph();
    translate([0,0,-eps]) difference() {
        cylinder(r=MIC_PAD_R, h=T_PK_TOP+eps, $fn=96);
        translate([0,0,-1]) cylinder(r=MIC_PAD_R0, h=T_PK_TOP+3, $fn=96);
    }
}

// ===================== BODY =====================
module grille() {
    for (r=[0:GR_ROWS-1]) {
        z = SPK_Z + (r-(GR_ROWS-1)/2)*GR_PITCH*0.6;
        n = (r%2==0) ? 7 : 6;
        for (k=[0:n-1]) {
            a = -90 + (k-(n-1)/2)*(2*GR_ANG/6.5);
            rotate([0,0,a]) translate([R-WALL/2, 0, z])
              rotate([0,90,0]) rotate([0,0,45])      // diamond = self-supporting
                cube([GR_HOLE/sqrt(2),GR_HOLE/sqrt(2),WALL+2], center=true);
        }
    }
}
module body() {
    difference() {
        union() {
            difference() {
                translate([0,0,BT]) union() {
                    cylinder(r=R, h=H-BT-CHAMF);
                    translate([0,0,H-BT-CHAMF]) cylinder(r1=R, r2=R-CHAMF, h=CHAMF);
                }
                translate([0,0,BT-eps]) cylinder(r=RI, h=ZTI-BT+eps);
            }
            // base screw bosses merged into the wall
            for (a=BOSS_ANG) rotate([0,0,a]) intersection() {
                translate([0,0,BT]) cylinder(r=R-1, h=ZTI-BT);
                hull() {
                    translate([BOSS_R,0,BT]) cylinder(d=BOSS_D, h=ZTI-BT);
                    translate([RI+1,0,BT]) cylinder(d=BOSS_D+2, h=ZTI-BT);
                }
            }
            // carrier bosses hanging from top
            for (t=C_TABS) translate([t[0],t[1],ZCB+C_FLOOR]) cylinder(d=7, h=ZTI-ZCB-C_FLOOR+eps);
            // mic pocket frames
            for (s=[-1,1]) translate([s*MIC_X, MIC_Y, ZTI-MIC_FR_H])
                intersection() {
                    difference() {
                        translate([-MIC_PCB[0]/2-1.6,-MIC_PCB[1]/2-1.6,0])
                            cube([MIC_PCB[0]+3.2, MIC_PCB[1]+3.2, MIC_FR_H+eps]);
                        translate([-MIC_PCB[0]/2,-MIC_PCB[1]/2,-1]) cube([MIC_PCB[0],MIC_PCB[1],MIC_FR_H+2]);
                        // wire exit notch (cable pass)
                        translate([-3, -MIC_PCB[1]/2-3, -1]) cube([6, 4, MIC_FR_H-1]);
                    }
                    translate([-s*MIC_X,-MIC_Y,-ZTI+MIC_FR_H]) cylinder(r=RI, h=H);
                }
        }
        // W window
        translate([0,0,ZTI-1]) cylinder(r=RC+WIN/2, h=TT+2, $fn=192);   // v2: halo + cap opening
        // mic holes + gasket recess
        for (s=[-1,1]) translate([s*MIC_X, MIC_Y, 0]) {
            translate([0,0,ZTI-1]) cylinder(d=MIC_HOLE, h=TT+2, $fn=24);
            translate([0,0,ZTI-GASKET_T]) cylinder(d=GASKET_D, h=GASKET_T+eps, $fn=40);
        }
        grille();
        if (TXT_ON) side_text();
        if (TOUCH_ON) touch_cuts();   // v3.4-touch: slider band + copper pocket
        // heat-set insert holes
        for (a=BOSS_ANG) rotate([0,0,a]) translate([BOSS_R,0,BT-eps]) cylinder(d=INSERT_D, h=INSERT_L+eps, $fn=40);
        // carrier self-tap holes
        for (t=C_TABS) translate([t[0],t[1],ZCB]) cylinder(d=SELF_TAP, h=ZTI-ZCB-0.6, $fn=24);
        // v3.2: wall is continuous; only the USB-C opening (overmold recess 12.6x7.1 +
        // 45deg funnel at the outer face) goes through it, coaxial with the base port
        usb_port_cut();
        // mute switch slot
        translate([-R-1, -SW_SLOT[0]/2, SW_Z-SW_SLOT[1]/2]) cube([WALL+4, SW_SLOT[0], SW_SLOT[1]]);
    }
}

// ===================== DIFFUSER =====================
// Printed lip-down (as modelled, z=0 on bed): no overhangs.
module diffuser() {
    // v2: flange spans the channel + carrier walls; visible halo is a thin 5 mm ring
    linear_extrude(LIP_T) ring2d(RC-CH_W/2-LIP_W, RC+CH_W/2+LIP_W);
    translate([0,0,LIP_T-eps]) linear_extrude(TT+eps) ring2d(RC-WIN/2, RC+WIN/2-CLR);
}

// ===================== CENTRE CAP (v2) =====================
// Charcoal disc filling the centre of the halo; printed face-down. Rests on the
// diffuser flange, held by one M3 self-tap through the carrier floor into its post.
CAP_Z = ZTI;   // world z of the cap underside
module cap() {
    difference() {
        union() {
            cylinder(r=RC-WIN/2-CLR, h=TT, $fn=192);
            translate([0,0,-(CAP_Z-ZCB-C_FLOOR)]) cylinder(d=CAP_POST, h=CAP_Z-ZCB-C_FLOOR+eps, $fn=40);
        }
        translate([0,0,-(CAP_Z-ZCB-C_FLOOR)-1]) cylinder(d=SELF_TAP, h=CAP_Z-ZCB-C_FLOOR+1+TT-CAP_SKIN, $fn=24);
        if (TOUCH_ON) cap_touch_cuts();   // v3.4-touch: mic dish/ring + glyph on top, copper annulus underneath
    }
}
// ===================== LED CARRIER =====================
// Printed floor-down (as modelled). White/opaque PLA.
module carrier() {
    h = C_FLOOR + C_DEPTH;
    difference() {
        union() {
            linear_extrude(h) ring2d(RC+CH_W/2, RC+CH_W/2+LIP_W+0.2);   // outer wall
            linear_extrude(h) ring2d(RC-CH_W/2-LIP_W-0.2, RC-CH_W/2);   // inner wall
            cylinder(r=RC+CH_W/2+LIP_W+0.2, h=C_FLOOR, $fn=192);       // full floor
            for (i=[0:len(C_TABS)-1]) hull() {
                translate([C_TABS[i][0],C_TABS[i][1],0]) cylinder(d=8, h=C_FLOOR);
                translate([C_TABJ[i][0],C_TABJ[i][1],0]) cylinder(d=6, h=C_FLOOR);
            }
        }
        // light channel (LED strip lies on floor)
        translate([0,0,C_FLOOR]) linear_extrude(h) W2d();
        translate([0,0,-1]) cylinder(d=3.4, h=C_FLOOR+2, $fn=24);      // cap screw
        if (TOUCH_ON) translate([0,MIC_WIRE_Y,-1]) cylinder(d=MIC_WIRE_D, h=C_FLOOR+2, $fn=32);   // v3.4: GPIO14 wire to the cap pad
        // screw holes
        for (t=C_TABS) translate([t[0],t[1],-1]) cylinder(d=3.4, h=C_FLOOR+2, $fn=24);
        // cable pass slot for strip wires (left-bottom tip)
        p = wpts();
        translate([p[0][0]-5, p[0][1]-1.75, -1]) cube([10, 3.5, C_FLOOR+2]);
    }
}

// ===================== BASE =====================
module clip4(h) { // 4 mm wide snap hook
    cube([1.6, 4, h]);
    translate([0,0,h-2.2]) hull() { cube([1.6,4,2.2]); translate([-1.2,0,0.9]) cube([1.2,4,0.6]); }
}
module clip(h) { // cantilever snap with 45 deg hook (prints without support)
    cube([1.6, 6, h]);
    translate([0,0,h-2.2]) hull() { cube([1.6,6,2.2]); translate([-0.9,0,0.9]) cube([0.9,6,0.6]); }
}
// ---- v3.3 (the maintainer 10/11/2026): board side-fence reinforcement (same fix as Friday v1.7 C23 / gauntlet v3.1) ----
// The 4 side fences (Y location of the board) were 1.8 mm thin and 26.3 mm tall, standing free. Same inner contact face
// (|y| = ESP_WID/2+0.15 = 12.85), same x start/end, same top (z 29.3). Growth is OUTWARD only:
//  front pair: 1.8 -> 3.6 mm and tied through to the wall line (clipped 0.35 inside the body wall): on -Y it is fused into
//              the USB bulkhead; on +Y (no bulkhead there, it stops at y=2 to clear the native USB) it becomes its own tie.
//  rear pair:  1.8 -> 3.6 mm, joined to the rear end stop (fills the 0.35 mm gap behind the board corner) and to the clamp post.
//  45 deg 4 mm root braces outward + 45 deg 4 mm fillet on each free end (end fillets start 0.3 mm outside the contact face).
// FENCE_REINF = false gives back v3.2 exactly.
FENCE_REINF = true;  FEN_T = 3.6;  FEN_FIL = 4.0;
module fence_reinf(x0) {
    yi = ESP_WID/2 + 0.15;  yo = yi + FEN_T;  zt = BT + ESP_RAIL + ESP_T + 1.2;
    xf0 = ESP_END_X - 3.4;  xs = x0 - 3.15;  xr1 = xs + 5.4;  xw = R + 5;
    yp = abs(USB_Y) + OM_W/2 + 0.35;   // 13.05: plug overmold edge 12.7 + 0.35
    intersection() {
        cylinder(r=RI-0.35, h=H);   // 0.35 off the body wall (CLR here is 0.2)
        for (sy=[-1,1]) mirror([0, sy>0 ? 0 : 1, 0]) {
            translate([xf0, yi, BT-eps]) cube([ESP_END_X + BH_GAP + eps - xf0, FEN_T, zt-BT]);   // front: 3.6 thick next to the board
            translate([ESP_END_X, yp, BT-eps]) cube([xw - ESP_END_X, yo - yp, zt-BT]);         // front: tie through to the wall line, kept >= 0.35 off the USB-C plug overmold
            translate([xs, yi, BT-eps]) cube([xr1 - xs, FEN_T, zt-BT]);                     // rear: 3.6 thick
            translate([xs, 12.5-eps, BT-eps]) cube([2.85, yi-12.5+2*eps, ESP_RAIL+ESP_T-0.2]); // rear: tie into the end stop (stop |y|<=12.5), 0.3 behind the board corner
            for (xr=[[xf0, xw], [xs, xr1]]) hull() {                                        // 45 deg outward root braces
                translate([xr[0], yo-eps, BT-eps]) cube([xr[1]-xr[0], eps, FEN_FIL]);
                translate([xr[0], yo-eps, BT-eps]) cube([xr[1]-xr[0], FEN_FIL, eps]);
            }
            hull() { translate([xf0-FEN_FIL, yi+0.3, BT-eps]) cube([FEN_FIL, FEN_T-0.3, eps]); translate([xf0-eps, yi+0.3, BT-eps]) cube([eps, FEN_T-0.3, FEN_FIL]); }
            hull() { translate([xr1, yi+0.3, BT-eps]) cube([FEN_FIL, FEN_T-0.3, eps]); translate([xr1, yi+0.3, BT-eps]) cube([eps, FEN_T-0.3, FEN_FIL]); }
        }
    }
}
module fence_old() let(x0 = ESP_END_X - ESP_LEN) for (sy=[-1,1]) for (fx=[[x0-3.15, 5.4], [ESP_END_X-3.4, 3.4]])
    translate([fx[0], sy>0 ? ESP_WID/2+0.15 : -ESP_WID/2-0.15-1.8, BT]) cube([fx[1], 1.8, ESP_RAIL+ESP_T+1.2]);
// ---- rigid ESP32 cradle: rails, rear end stop, side fences, clamp posts ----
module esp_cradle() {
    x0 = ESP_END_X - ESP_LEN;
    // two rails under the board, between the header rows (Duponts below stay free)
    for (sy=[-1,1]) translate([x0+0.5, sy*6-1.5, BT-eps]) cube([ESP_LEN-1.5, 3, ESP_RAIL]);
    // cross ribs (stiffness) at both ends + middle, low (wires pass above)
    for (x=[x0+0.5, ESP_END_X-4]) translate([x, -7.5, BT-eps]) cube([3, 15, ESP_RAIL]);
    translate([x0+25, -7.5, BT-eps]) cube([3, 15, 8]);
    // rear END STOP behind the board (absorbs the cable insertion force), full width,
    // under the module overhang; top 0.2 below PCB top so the module never touches it
    translate([x0-0.15-3, -12.5, BT-eps]) cube([3, 25, ESP_RAIL+ESP_T-0.2]);
    // diagonal gussets feeding the stop load into the floor
    for (sy=[-1,1]) translate([x0-3.15, sy*9-1.5, BT-eps]) hull() {
        cube([3, 3, ESP_RAIL+ESP_T-0.2]); translate([-10,0,0]) cube([1, 3, 1]); }
    // side fences (Y location) in the pin-free zones at both ends
    for (sy=[-1,1]) for (fx=[[x0-3.15, 5.4], [ESP_END_X-3.4, 3.4]])
        translate([fx[0], sy>0 ? ESP_WID/2+0.15 : -ESP_WID/2-0.15-1.8, BT-eps])
            cube([fx[1], 1.8, ESP_RAIL+ESP_T+1.2]);
    if (FENCE_REINF) fence_reinf(x0);   // v3.3 (the maintainer 10/11): reinforced side fences
    // clamp posts (M3 heat-set insert on top)
    for (sy=[-1,1]) translate([CL_X, sy*CL_PY, BT-eps]) cylinder(d=CL_PD, h=CL_ZB-BT+eps);
    // post web to the stop (rigidity)
    for (sy=[-1,1]) translate([CL_X-1.5, sy>0 ? 12 : -CL_PY, BT-eps]) cube([3, CL_PY-12, 10]);
}
// ---- USB bulkhead: the port lives in the BASE, in the same part as the cradle ----
module usb_bulkhead() {
    intersection() {
        translate([BH_X0, BH_Y[0], BT-eps]) cube([R, BH_Y[1]-BH_Y[0], BH_ZT-BT]);
        cylinder(r=RI-CLR, h=H);   // v3.2: stays inside the wall -> body slides straight down
    }
}
module usb_port_cut() {
    // tight frame around the receptacle
    translate([BH_X0-1, USB_Y-USB_RW/2-USB_TOL, USB_ZC-USB_RH/2-USB_TOL])
        cube([SLOT_T+1+eps, USB_RW+2*USB_TOL, USB_RH+2*USB_TOL]);
    // overmold recess (guides the plug) + 45 deg funnel at the outer face
    ow = OM_W+2*OM_TOL; oh = OM_H+2*OM_TOL;
    xo = sqrt(R*R - USB_Y*USB_Y);   // outer surface at the port
    hull() {
        translate([BH_X0+SLOT_T, USB_Y-ow/2, USB_ZC-oh/2]) cube([xo-BH_X0-SLOT_T-FUN_CH, ow, oh]);
        translate([xo-FUN_CH, USB_Y-ow/2, USB_ZC-oh/2]) cube([eps, ow, oh]);
        translate([xo+1, USB_Y-ow/2-FUN_CH-1, USB_ZC-oh/2-FUN_CH-1]) cube([eps, ow+2*FUN_CH+2, oh+2*FUN_CH+2]);
    }
}
// ---- clamp bar: printed flat, 2x M3x8 into the posts, 1 mm pad on the module ----
module clamp() {
    difference() {
        hull() for (sy=[-1,1]) translate([CL_X, sy*CL_PY, 0]) {
            cylinder(d=CL_PD, h=CL_T); translate([-CL_BW/2, -0.1, 0]) cube([CL_BW, 0.2, CL_T]); }
        for (sy=[-1,1]) translate([CL_X, sy*CL_PY, -1]) {
            cylinder(d=3.4, h=CL_T+2, $fn=24);
            translate([0,0,CL_T+1-(CSK_D-3.2)/2]) cylinder(d1=3.2, d2=CSK_D, h=(CSK_D-3.2)/2+eps, $fn=40);
        }
        // keep the waist narrow between the posts
        for (sy=[-1,1]) translate([CL_X+sy*(CL_BW/2+20), 0, CL_T/2]) cube([40, 2*CL_PY-CL_PD-1, CL_T+2], center=true);
    }
}
module base() {
    difference() {
        union() {
            cylinder(r=R, h=BT);
            // locator ring (fits inside body wall)
            difference() {
                cylinder(r=RI-CLR, h=BT+2.5);
                cylinder(r=RI-CLR-1.8, h=BT+3);
                for (a=BOSS_ANG) rotate([0,0,a]) translate([BOSS_R,0,0]) cylinder(d=BOSS_D+7, h=20);
                translate([RI-8, BH_Y[0]-1, 0]) cube([12, BH_Y[1]-BH_Y[0]+2, 20]);
                translate([-RI-4, -SW_TAB/2-3, 0]) cube([10, SW_TAB+6, 20]);
                translate([-30, SPK_Y-12, 0]) cube([60, 12, 20]);
            }
            esp_cradle();
            usb_bulkhead();
            // amp frame
            translate([AMP_POS[0], AMP_POS[1], BT-eps]) difference() {
                translate([-AMP[0]/2-1.6,-AMP[1]/2-1.6,0]) cube([AMP[0]+3.2, AMP[1]+3.2, 4]);
                translate([-AMP[0]/2,-AMP[1]/2,2]) cube([AMP[0],AMP[1],5]);
                translate([-AMP[0]/2+2,-AMP[1]/2+2,-1]) cube([AMP[0]-4,AMP[1]-4,5]); // underside pins
                translate([-4, AMP[1]/2-1, 1.5]) cube([8, 4, 5]);              // wire exit
            }
            // speaker cradle: drop-in U-slot facing the side grille
            translate([0, SPK_Y, 0]) difference() {
                intersection() {
                    translate([-25, 0, BT-eps]) cube([50, 1.5+SPK_RIM+0.4+2, SPK_Z+14-BT]);
                    translate([0,-SPK_Y,0]) cylinder(r=RI-CLR, h=H);
                }
                // rim slot (open at top)
                translate([0, 1.5, 0]) rotate([-90,0,0]) hull() {
                    translate([0,-SPK_Z,0]) cylinder(d=SPK_D, h=SPK_RIM+0.4);
                    translate([0,-SPK_Z-40,0]) cylinder(d=SPK_D, h=SPK_RIM+0.4);
                }
                // front sound opening
                translate([0,-1,0]) rotate([-90,0,0]) hull() {
                    translate([0,-SPK_Z,0]) cylinder(d=SPK_OPEN, h=20);
                    translate([0,-SPK_Z-40,0]) cylinder(d=SPK_OPEN, h=20);
                }
                // rear opening for the basket/magnet
                translate([0,1.5+SPK_RIM,0]) rotate([-90,0,0]) hull() {
                    translate([0,-SPK_Z,0]) cylinder(d=SPK_REAR, h=20);
                    translate([0,-SPK_Z-40,0]) cylinder(d=SPK_REAR, h=20);
                }
            }
            // mute switch holder (SS12D10) against the -x wall
            intersection() { cylinder(r=RI-CLR, h=H);
            translate([-RI+CLR-0.5, 0, BT-eps]) difference() {
                translate([0, -SW_BODY[0]/2-2, 0]) cube([SW_BODY[1]+2.7, SW_BODY[0]+4, SW_PINH+SW_BODY[2]]);
                translate([-1, -SW_BODY[0]/2, SW_PINH]) cube([SW_BODY[1]+1.6, SW_BODY[0], 10]);    // body (wall curvature allowance)
                translate([-1, -SW_TAB/2, SW_PINH]) cube([1.6, SW_TAB, 10]);                         // tabs
                translate([0.6, -3.6, -1]) cube([2.2, 7.2, SW_PINH+2]);                              // 3 pins
                translate([SW_BODY[1]-0.4, -3.6, 1.5]) cube([4, 7.2, SW_PINH]);                        // wire exit
            }}
        }
        // countersunk M3 screws
        for (a=BOSS_ANG) rotate([0,0,a]) translate([BOSS_R,0,-eps]) {
            cylinder(d=3.4, h=BT+5, $fn=24);
            cylinder(d1=CSK_D, d2=3.2, h=(CSK_D-3.2)/2, $fn=40);
        }
        // rubber feet recesses
        for (a=[45,135,225,315]) rotate([0,0,a]) translate([FOOT_R,0,-eps]) cylinder(d=FOOT_D, h=FOOT_T);
        // insert holes in the clamp posts
        for (sy=[-1,1]) translate([CL_X, sy*CL_PY, CL_ZB-INSERT_L]) cylinder(d=INSERT_D, h=INSERT_L+1, $fn=40);
        usb_port_cut();
        // ventilation slots under the ESP32
        for (i=[0:6]) translate([ESP_END_X-48+i*6.5, -3.5, -1]) cube([2.5, 7, BT+2]);
        // vent behind speaker magnet
        for (i=[-2:2]) translate([i*6-1.25, -38, -1]) cube([2.5, 12, BT+2]);
    }
}

// ===================== COMPONENT DUMMIES (fit check / preview) =====================
module esp_dummy() {
    zp = ZP;
    color("darkgreen") translate([ESP_END_X-ESP_LEN, -ESP_WID/2, zp]) cube([ESP_LEN, ESP_WID, ESP_T]);
    color("silver") translate([MOD_X0, -MOD_W/2, zp+ESP_T]) cube([MOD_W, MOD_W, MOD_T]);
    // USB-C receptacles (COM + native)
    color("silver") for (y=[USB_Y, -USB_Y]) translate([ESP_END_X+USB_PROTR-USB_RL, y-USB_RW/2, zp+ESP_T]) cube([USB_RL, USB_RW, USB_RH]);
}
module dupont_env() { // worst case: header + Dupont housings + wire bend, both sides
    for (sy=[-1,1]) {
        color("black") translate([HDR_X0, sy*ESP_PINS-1.3, ZP-HDR_PL-DUP_L]) cube([HDR_X1-HDR_X0, 2.6, HDR_PL+DUP_L]);
        color("black") translate([HDR_X0, sy*ESP_PINS-1.3, ZP+ESP_T]) cube([HDR_X1-HDR_X0, 2.6, HDR_PL+DUP_L]);
    }
}
module wire_env() { // wire bend zones (may touch soft wires, must not hit hard parts)
    for (sy=[-1,1]) {
        color("orange",0.4) translate([HDR_X0, sy*ESP_PINS-1.3, ZP-HDR_PL-DUP_L-WIRE_BEND+0.3]) cube([HDR_X1-HDR_X0, 2.6, WIRE_BEND-0.3]);
        color("orange",0.4) translate([HDR_X0, sy*ESP_PINS-1.3, ZP+ESP_T+HDR_PL+DUP_L]) cube([HDR_X1-HDR_X0, 2.6, WIRE_BEND]);
    }
}
module plug_dummy() { // USB-C plug inserted in the COM port
    color("silver") translate([ESP_END_X+USB_PROTR-6.2, USB_Y-8.25/2, USB_ZC-2.4/2]) cube([6.65, 8.25, 2.4]);
    color("dimgray") translate([ESP_END_X+USB_PROTR+0.45, USB_Y-OM_W/2, USB_ZC-OM_H/2]) cube([25, OM_W, OM_H]);
}
module dummies() {
    esp_dummy(); dupont_env();
    color("dimgray") translate([0, SPK_Y+1.5, SPK_Z]) rotate([-90,0,0]) {
        cylinder(d=41, h=SPK_RIM-0.2); translate([0,0,3]) cylinder(d1=36, d2=28, h=SPK_DEPTH-3); }
    color("purple") translate([AMP_POS[0]-9.25, AMP_POS[1]-8.75, BT+2]) cube([18.5, 17.5, 1.6]);
    color("blue") translate([-RI+CLR+0.05, -4.25, BT+SW_PINH]) cube([3.6, 8.5, 3.5]);
    color("silver") translate([-RI-1.6, -0.75, SW_Z-0.75]) cube([4.2, 1.5, 1.5]);
}
// ===================== ASSEMBLY =====================
module assembled(ex=0) {
    color("#3A3D40")    translate([0,0,0*ex]) base();
    color("#3A3D40")    translate([0,0,1.6*ex]) body();
    color("#3A3D40")    translate([0,0,CAP_Z+3.3*ex]) cap();
    color("white")      translate([0,0,ZCB+2.6*ex]) carrier();
    color("lightcyan",0.8) translate([0,0,ZTI-LIP_T+3.3*ex]) diffuser();
    color("orange") translate([0,0,CL_ZB+1.0*ex]) clamp();
}

if (part=="all")      assembled(0);
if (part=="text2d")   tag2d();
if (part=="body_up")  body();
if (part=="dummies")  { dummies(); plug_dummy(); }
if (part=="all_parts") { assembled(0); dummies(); }
if (part=="exploded") assembled(14);
if (part=="body")     translate([0,0,H]) rotate([180,0,0]) body();   // print top-down
if (part=="diffuser") diffuser();
if (part=="carrier")  carrier();
if (part=="base")     base();
if (part=="clamp")    clamp();
if (part=="cradle")   { color("gold") base(); color("orange") translate([0,0,CL_ZB]) clamp(); esp_dummy(); plug_dummy(); }
if (part=="cradle_dupont") { color("gold") base(); color("orange") translate([0,0,CL_ZB]) clamp(); esp_dummy(); dupont_env(); wire_env(); plug_dummy(); }
if (part=="usb_closeup") { color("gold") base(); color("gold",0.5) body(); esp_dummy(); plug_dummy(); }
if (part=="usb_section") intersection() { union() { color("gold") base(); color("khaki") body(); esp_dummy(); plug_dummy(); }
    translate([20, USB_Y, 0]) cube([80, 0.01+40, 200], center=false); }
// collision tests: each must render EMPTY
module hard_parts() { base(); body(); translate([0,0,ZCB]) carrier(); translate([0,0,ZTI-LIP_T]) diffuser(); translate([0,0,CL_ZB]) clamp(); }
if (part=="hit_dummies") intersection() { hard_parts(); dummies(); }
if (part=="hit_wires")   intersection() { hard_parts(); wire_env(); }
if (part=="hit_plug")    intersection() { hard_parts(); plug_dummy(); }
if (part=="hit_body_base") intersection() { body(); base(); }
if (part=="hit_clamp")   intersection() { translate([0,0,CL_ZB]) clamp(); union() { body(); translate([0,0,ZCB]) carrier(); } }
// v3.2 assembly path: body lowered onto the base from SLIDE_DZ above must not hit it
SLIDE_DZ = 0;
if (part=="hit_slide") intersection() { translate([0,0,SLIDE_DZ]) body(); base(); }
if (part=="usb_outside") { color("gold") base(); color("gold") body(); }

// ---- render exports (assembled coordinates) ----
if (part=="r_body")     body();
if (part=="r_base")     base();
if (part=="r_carrier")  translate([0,0,ZCB]) carrier();
if (part=="r_diffuser") translate([0,0,ZTI-LIP_T]) diffuser();
if (part=="r_clamp")    translate([0,0,CL_ZB]) clamp();
if (part=="r_pcb")      translate([ESP_END_X-ESP_LEN, -ESP_WID/2, ZP]) cube([ESP_LEN, ESP_WID, ESP_T]);
if (part=="r_metal")    { translate([MOD_X0, -MOD_W/2, ZP+ESP_T]) cube([MOD_W, MOD_W, MOD_T]);
                          for (y=[USB_Y, -USB_Y]) translate([ESP_END_X+USB_PROTR-USB_RL, y-USB_RW/2, ZP+ESP_T]) cube([USB_RL, USB_RW, USB_RH]); }
if (part=="r_speaker")  translate([0, SPK_Y+1.5, SPK_Z]) rotate([-90,0,0]) { cylinder(d=41, h=SPK_RIM-0.2); translate([0,0,3]) cylinder(d1=36, d2=28, h=SPK_DEPTH-3); }
if (part=="r_amp")      translate([AMP_POS[0]-9.25, AMP_POS[1]-8.75, BT+2]) cube([18.5, 17.5, 1.6]);
if (part=="r_mics")     for (s=[-1,1]) translate([s*MIC_X-7, MIC_Y-6, ZTI-1-1.0]) cube([14, 12, 1.0]);
if (part=="r_cap")      translate([0,0,CAP_Z]) cap();
if (part=="cap")        translate([0,0,TT]) rotate([180,0,0]) cap();   // print face-down
if (part=="hit_v2")     { intersection() { body(); translate([0,0,ZTI-LIP_T]) diffuser(); }
                          intersection() { body(); translate([0,0,ZCB]) carrier(); }
                          intersection() { body(); translate([0,0,CAP_Z]) cap(); }
                          intersection() { translate([0,0,ZTI-LIP_T]) diffuser(); translate([0,0,CAP_Z]) cap(); }
                          intersection() { translate([0,0,ZTI-LIP_T]) diffuser(); translate([0,0,ZCB]) carrier(); }
                          intersection() { translate([0,0,ZCB]) carrier(); translate([0,0,CAP_Z]) cap(); }
                          intersection() { base(); translate([0,0,ZCB]) carrier(); }
                          intersection() { dummies(); translate([0,0,ZCB]) carrier(); } }
if (part=="r_led")      translate([0,0,ZCB+C_FLOOR]) linear_extrude(0.6) offset(delta=-1.5) W2d();

// pairwise collision tests (each should be empty or eps-thin contact)
if (part=="h_bd") intersection() { body(); translate([0,0,ZTI-LIP_T]) diffuser(); }
if (part=="h_bc") intersection() { body(); translate([0,0,ZCB]) carrier(); }
if (part=="h_bk") intersection() { body(); translate([0,0,CAP_Z]) cap(); }
if (part=="h_dk") intersection() { translate([0,0,ZTI-LIP_T]) diffuser(); translate([0,0,CAP_Z]) cap(); }
if (part=="h_dc") intersection() { translate([0,0,ZTI-LIP_T]) diffuser(); translate([0,0,ZCB]) carrier(); }
if (part=="h_ck") intersection() { translate([0,0,ZCB]) carrier(); translate([0,0,CAP_Z]) cap(); }
if (part=="h_xc") intersection() { base(); translate([0,0,ZCB]) carrier(); }
if (part=="h_mc") intersection() { dummies(); translate([0,0,ZCB]) carrier(); }

// v3.3 checks / exports
if (part=="g_fence_reinf") fence_reinf(ESP_END_X - ESP_LEN);
if (part=="g_fence_old")   fence_old();
if (part=="g_dupont") dupont_env();
if (part=="g_wires")  wire_env();
if (part=="g_plug")   plug_dummy();
if (part=="g_dummies") dummies();
if (part=="hit_fence") intersection() { fence_reinf(ESP_END_X - ESP_LEN); union() { dummies(); wire_env(); plug_dummy(); body(); translate([0,0,ZCB]) carrier(); translate([0,0,ZTI-LIP_T]) diffuser(); translate([0,0,CL_ZB]) clamp(); translate([0,0,CAP_Z]) cap(); } }
if (part=="hit_fence_slide") intersection() { fence_reinf(ESP_END_X - ESP_LEN); translate([0,0,0.5]) body(); }

// ---------- v3.4-touch validation (each must render EMPTY / produce no volume) ----------
module touch_features() {   // everything the inner pockets must not touch
    translate([0,0,ZCB]) carrier(); translate([0,0,ZTI-LIP_T]) diffuser(); translate([0,0,CAP_Z]) cap(); base();
    translate([0,0,CL_ZB]) clamp(); dummies();
    for (a=BOSS_ANG) rotate([0,0,a]) translate([BOSS_R,0,BT]) cylinder(d=BOSS_D, h=ZTI-BT);
    for (t=C_TABS) translate([t[0],t[1],ZCB+C_FLOOR]) cylinder(d=7, h=ZTI-ZCB-C_FLOOR);
    for (s=[-1,1]) translate([s*MIC_X-MIC_PCB[0]/2-1.6, MIC_Y-MIC_PCB[1]/2-1.6, ZTI-MIC_FR_H]) cube([MIC_PCB[0]+3.2, MIC_PCB[1]+3.2, MIC_FR_H]);
    translate([0, SPK_Y+1.5, SPK_Z]) rotate([-90,0,0]) { cylinder(d=41, h=SPK_RIM-0.2); translate([0,0,3]) cylinder(d1=36, d2=28, h=SPK_DEPTH-3); }
}
if (part=="hit_touch_inner") intersection() { touch_inner(); touch_features(); }
if (part=="hit_touch_outer") intersection() { touch_outer(); union() { grille(); side_text(); usb_port_cut(); translate([-R-1, -SW_SLOT[0]/2, SW_Z-SW_SLOT[1]/2]) cube([WALL+4, SW_SLOT[0], SW_SLOT[1]]);
    for (s=[-1,1]) translate([s*MIC_X, MIC_Y, ZTI-10]) cylinder(d=GASKET_D+3, h=20); } }
// the cap pocket must not reach the screw post or its screw hole; the wire hole must clear the post
if (part=="hit_cap_pocket_post") intersection() { translate([0,0,-eps]) difference() { cylinder(r=MIC_PAD_R, h=T_PK_TOP+eps, $fn=96); translate([0,0,-1]) cylinder(r=MIC_PAD_R0, h=T_PK_TOP+3, $fn=96); }
    translate([0,0,-20]) cylinder(d=CAP_POST+0.4, h=40, $fn=40); }
if (part=="hit_wirehole_post") intersection() { translate([0,MIC_WIRE_Y,ZCB-1]) cylinder(d=MIC_WIRE_D, h=20, $fn=32); translate([0,0,CAP_Z]) cap(); }
if (part=="render_inlay") union() {
    intersection() { slider_icons(); cylinder(r=R-T_GROOVE, h=H, $fn=360); }
    translate([0,0,H-T_DISH-T_ICON]) linear_extrude(T_ICON) rotate([0,0,MIC_GLYPH_ROT]) mic_glyph();
}
