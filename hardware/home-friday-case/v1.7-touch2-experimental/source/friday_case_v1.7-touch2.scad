// =====================================================================
//  FRIDAY CASE v1.7-touch2 (2026-11-28, from v1.7)  -  DRAFT, NOT FOR PRODUCTION
//  v1.7-touch2 = v1.7-touch with the MIC touch area moved to the CENTRE of the top (on the CAP), icon upright as read from the
//  'Friday' side (-X). Body keeps ONLY the slider (C24); cap gets the dish/ring + glyph + copper annulus (C25); carrier gets one 4 mm wire hole (C25).
//  v1.7-touch (first try, mic front-right on the body) kept in source/friday_case_v1.7-touch1_prev.scad.
//  FRIDAY CASE v1.7-touch (2026-11-28, from v1.7)  -  DRAFT, NOT FOR PRODUCTION
//  v1.7-touch = v1.7 + capacitive touch markings 'direction B' ported from office case v4.3-touchB (C24, body() ONLY).
//  TOUCH_ON=false gives back the v1.7 body exactly.  Original v1.7 kept in source/friday_case_v1.7_orig.scad.
//  FRIDAY CASE v1.7 (2026-11-10, from v1.6)  -  DRAFT, NOT FOR PRODUCTION
//  ESP32-S3 voice device enclosure, D120 x H70, charcoal, halo-ring top light.
//  Base model: ../sarandip_office_case.scad (copy in src/), which came from
//  3d/v2/sarandip_v2.scad <- office case v3.2. Internal features ported from the case the maintainer
//  actually printed and assembled: 3d/office-cylinder/office_cylinder.scad v4.2 (copy in
//  src/office_cylinder_v4.2.scad, byte-identical to the scad inside office-case-v4.2.zip).
//
//  part = "all" | "body" | "base" | "carrier" | "diffuser" | "cap" | "clamp"   (print-oriented)
//       | "r_*" (assembled coords for renders) | "hit_*" (collision tests: must be EMPTY)
//       | "sec_*" (section views) | "info" (echo of the key numbers)
//
//  [MEDIDO]   = measured by the maintainer (plastic caliper photos, 2026-11-01, +/-0.3..0.5 mm)
//  [V4.2]     = copied from office_cylinder.scad v4.2 (printed and assembled, fit confirmed by the maintainer)
//  [ESTIMATE] = not verified, named parameter, CHECK BEFORE PRINTING
//  [PLACEHOLDER] = push button not chosen yet: every button number is provisional
//
// ----------------------------- CHANGELOG vs sarandip_office_case.scad -----------------------------
//  C1  Side text: "Capture / Serendipity" (0 deg) removed. "Friday" debossed 0.9 mm at 180 deg
//      (the side where v4.2 had the brand wordmark), font Pacifico Regular, size 16 (~62 mm wide,
//      arc +/-30 deg). Baseline z=30 (text z ~19.9..50.9, centre ~35.4): same place as the brand
//      wordmark (centre z 36.5 at H70 in v2 / 39 at H75 in v4.2). No brand, no "W".
//  C2  ESP32 board: DevKitC-1 numbers (62.86 x 25.4, Micro-USB style) replaced by the maintainer's real
//      YD-ESP32-S3 ("YD-ESP32-23 2022-V1.3"): 57.1 mm pin edge -> USB-C front [MEDIDO], 64.1 with
//      antenna [MEDIDO], width 28.4 [MEDIDO], PCB+USB-C 4.4 [MEDIDO], antenna band 18.2 [MEDIDO].
//  C3  Board height: see C15 (board upside down). PCB component face z = 36.8.
//      The USB-C frame/recess/body opening follow the board (same relation to the PCB as v4.2).
//  C4  USB-C COM opening: lateral position (y=-6), width (frame 9.6, recess 13.2) and height of the
//      frame/recess (4.0 / 7.7) copied from v4.2, not recalculated [V4.2]. 2nd (native) port frame
//      in the base moved to the measured pitch (11.3) and widened to 10.6 so it can never block
//      the board.
//  C5  Rear stop: was 3 mm thin corner posts (v4.2) / one 3 mm plate (generic). Now: 5 mm thick
//      full-width wall (y +/-16.35) whose two side blocks (|y| 10.1..16.35, outside the antenna
//      band) push on the PCB rear edge 1.2 mm high, a low tie beam under the antenna band (no
//      contact, 2.1 mm below the antenna), two 5 mm buttresses 13 mm deep at the floor, 3 mm
//      fillets. Stop face at X0-0.25 from the real (shorter) board, so it can no longer slide back.
//  C6  (replaced by C15) support pads under the USB-C shells instead of a module-end rib.
//  C7  Clamp bar (kept, v4.2 position over the shield, CL_X = X0+15, posts at y +/-22): posts
//      9.5 -> 10 mm with a 16 mm base flare and two webs (outward + to the rear stop) [V4.2 + new].
//  C8  Amplifier bay (MAX98357A): generic had the old v3.2 spot (-34,18). Ported from v4.2
//      (28,-28, header toward the board) and MIRRORED to (28,+28), header edge toward the board
//      (-Y), speaker terminal edge toward +Y. Reason: on the YD board the J1 row
//      (3V3 RST 4..14 5V G, which carries GPIO10-13/5V/GND for the amp) is on the NATIVE-USB side,
//      opposite to the COM port; v4.2 assumed J1 on the COM side (-Y). See CHANGES.md (question).
//      -> superseded by C18.
//  C17 (the maintainer 01/11) CAP centre post D8 + 2.6 self-tap -> D9.5 + M3 brass insert 4.5 x 5.5 (+0.5 chamfer)
//      at its lower end + 3.2 overrun (0.8 skin on the cap top). Insert from below, cap upside down.
//  C18 (the maintainer 01/11) Amp back on the SPEAKER side (28,-28). Its premise (J1 on +Y, jumpers crossing
//      UNDER the board through a rail gap x 26..44) was WRONG -> corrected by C20.
//  C22 (the maintainer 08/11, v1.6) Mic beds only: SEAT_H 1.2->2.2 (board 1.0 deeper; port-side solder/pin room
//      1.2->2.2 under the ceiling, gasket ring follows), pocket clearance 0.35->0.55/side (D 15.7->16.1),
//      lip slack 0.15->0.35. Nothing else changed. Fine fit only after a physical print.
//  C23 (the maintainer 10/11, v1.7) Board side fences ("barras" in the maintainer's photo) were 1.8 mm thin and 36.6 mm tall; the front
//      pair (3.4 x 1.8, free-standing 0.3 mm from the bulkhead) broke on contact. Same inner contact face (|y| 14.55),
//      same x start/end, same top (z 39.6): thickness 1.8 -> 3.6 OUTWARD, front pair fused into the USB bulkhead,
//      rear pair full 3.6 along the stop, 45 deg 4 mm root fillets. FENCE_REINF=false gives back v1.6. Nothing else changed.
//  C19 Speaker keepers [V4.2 SPK_KEEP] restored (lost in the port; generic never had them): 2 fingers
//      5 x 3 at |x| 10..15 in the rim-slot plane, from 0.4 above the rim (z 42.3) to the top.
//  C20 (the maintainer 01/11, fact from the built office case v4.2) With the board UPSIDE DOWN, the J1 row (3V3, 5V, GND,
//      GPIO4-13: mics, mute, LED, amp) faces the SPEAKER side (-Y); every jumper arrives on that side.
//      J1_SIDE = -1. Amp at (28,-28) with its header pins UP and the header edge toward the board/J1
//      (+Y), speaker terminals toward the speaker (-Y): ~20 mm jumpers. The C18 rail gap is removed
//      (rails back to the continuous v1/C15 rails); C8's "J1 on the native-USB side (+Y)" is withdrawn.
//      Board, stop, clamp, antenna (-X end, centred), rails and COM opening do not depend on J1 side.
//  C21 (the maintainer 01/11, 19h) REVERTS C20 and confirms C8 / v1.1 + v1.3 J1 side: J1 row (3V3 .. 5V GND) on +Y,
//      OPPOSITE the speaker. Amp bay back to (28,+28) (v1.1 spot, opposite the speaker), rotated so the
//      header (jumpers) faces RIGHT and the speaker terminal faces LEFT. RIGHT/LEFT = seen from ABOVE
//      with +X (USB-C/COM end) to the right and +Y (mics, back) up; speaker at the bottom (-Y).
//      AMP_HDR_ANG = 0 (header toward +X). Rails stay continuous (no C18 gap: nothing crosses under the
//      board). Wire envelopes: J1 -> amp (~25 mm), speaker wire borne -> riser beside the amp -> OVER the
//      board (x 16..22, z 41..48.5) -> down onto the speaker's upward terminals (~115 mm), mic bundle
//      rising at x -1.5..4.5 (+Y edge), mute wire to the bottom button around the amp/clamp post.
//  C9  Mute slide switch SS12D00 (slot in body + holder in base) REMOVED. Replaced by a parametric
//      PUSH-BUTTON opening (all numbers in the BUTTON block below): 12 mm latching button (Torres,
//      M12x0.75, hole 12.2, bezel D14, nut 16.1 a/c, 24.5 deep) [DESENHO, DRAFT].
//  C14 (2026-11-01 15:48, the maintainer) Button moved from the side wall to the BOTTOM of the base, axis
//      vertical, pressed from below (lift the device). Side wall has NO hole: "Friday" stands
//      alone. Hole 12.2 at (-38, 0); 45 deg niche D24 -> D19 flat ceiling at z=2.5 so the bezel
//      (1.5 proud) ends 1.0 mm ABOVE the bottom plane (+2 mm of EVA feet = 3 mm above the table);
//      panel 2.6 (z 2.5..5.1) on an inner boss D22 with 45 deg skirt = flat D18 nut seat;
//      vertical keep-out D16 up to z=37 (24.5 + 10 mm wires). Side spot-face/pad and the
//      locator-ring cut of the side version removed.
//  C10 Mics: rectangular 14.2x12.2 pocket (v3.2, did not fit the maintainer's round 15 mm INMP441 boards)
//      -> v4.2 round bottom-port pocket with seal ring and slide-in lips [V4.2], re-placed on
//      r=48 mm with a TANGENTIAL slide so it clears the halo carrier (mic spacing 60 -> 58.6 mm).
//  C12 Halo ring = office case W channel [V4.2]: LED channel 13 -> 12 mm (LED_CH), strip 10 mm (LED_W),
//      visible diffuser ring 5 -> 12 mm wide (WIN = LED_CH, like the office case W stroke). Cap radius
//      26.2 -> 22.7, carrier outer r 38.2 -> 37.2. the maintainer: "encaixou bem a fita e ficou bonito".
//  C13 Mics moved to the side OPPOSITE the speaker: (+/-29.3, +38.0) instead of the front
//      (+/-30, -42). Sound holes follow. Speaker unchanged. Mic-to-speaker centre distance
//      ~51 -> ~100 mm (better isolation for barge-in / interruption detection).
//  C15 (the maintainer 15:54) Board UPSIDE DOWN as in the v4.2 build (module, USB-C, header plastic facing
//      down). Toothpick = 1.5 mm UNDER THE USB-C connectors. => two pads under the USB-C shells at
//      z 34.0 (v4.2 rail 32.5 + 1.5), rails lowered to 33.7 to carry the module shield (board level),
//      PCB component face z 36.8; COM frame/recess stay at the v4.2 ABSOLUTE height (centre 35.8),
//      real connector 34.0..36.8 (centre 35.4) inside the 33.8..37.8 frame; rear-stop tie beam 2 mm
//      under the downward antenna overhang; clamp bar clears the upward solder stubs and presses the
//      PCB back with a centre nose + 1 mm EVA. The 2.0 mm "toothpick" estimate is gone.
//      Rails sit at 33.7 only under the module; elsewhere they are 2 mm lower (RAIL_RELIEF) for the SMD parts under the board.
//  C16 (the maintainer 01/11) LED-carrier screw posts in the body (3x, r=43 at 30/150/270 deg): D7 + 2.6
//      self-tap -> D9.5 + M3 heat-set insert hole 4.5 x 5.5 (+0.5 chamfer) + 3.2 overrun, exactly as the
//      3 body bosses that worked; carrier tab pads D8 -> D9.5. Grown concentric (both sides free).
//  C11 Fits from the real build [V4.2]: CLR 0.2 -> 0.3, heat-set insert hole 5.1 -> 4.5 (the maintainer's
//      inserts, OD ~4.6), speaker rim slot 41.6 -> 40.8 (speaker OD 40 measured).
//  C24 (the maintainer 28/11, v1.7-touch) Touch direction B on the BODY only (see touch block before module body):
//      debossed volume slider '-  <->  +' on the FRONT wall (-Y, above the speaker grille) at z=52, and a debossed
//      microphone touch dish on the TOP face, front-right (angle MIC_ANG=-60 deg, r=47). Inside: copper-tape pockets
//      thin the wall (2.2 -> 1.6) and the top (3.0 -> 1.6). Base/carrier/diffuser/cap/clamp are v1.7, untouched.
//  C25 (the maintainer 28/11, v1.7-touch2) Mic touch area moved to the CENTRE of the top and onto the CAP (the body top at the centre is the
//      open halo window r<35; the cap Ø45.4 sits in it). Cap: dish D26 x 0.4 (or ring 0.9) + mic glyph 0.3 deeper, rotated -90 deg so the
//      capsule points +X: upright when read from -X, the 'Friday' side. Copper-tape ANNULUS pocket r 5.8..12 (top 3.0 -> 1.6) around the
//      screw post (which must stay solid under it). Screw overrun hole shortened (CAP_SKIN 0.8 -> 2.0) so >=1.3 mm stays under the glyph.
//      Carrier: one D4 wire hole through the floor at (0,9) (the wire cannot cross the inner wall / diffuser lip, and the centre hole holds the screw).
//      Body: mic dish + pocket of v1.7-touch REMOVED; slider unchanged.
//  Unchanged: D120, H70, wall 2.2, top 3.0, base 3.0, halo ring/diffuser/cap/carrier, speaker
//  cradle + grille, bosses/screws, feet, vents.
// =====================================================================
part = "all";
$fn = 96;

// ---------- Envelope (generic) ----------
D        = 120;
H        = 70;
WALL     = 2.2;    // side wall (>= 1.6 OK for 0.4 nozzle)
TT       = 3.0;
BT       = 3.0;
CHAMF    = 2.0;
CLR      = 0.3;    // C11 [V4.2] (generic 0.2)
FIT      = 0.35;   // [V4.2] per-side clearance of pockets

// ---------- Halo ring / carrier (generic, unchanged) ----------
LIP_W    = 2.0;  LIP_T = 1.6;
C_FLOOR  = 2.0;  C_DEPTH = 11.0;
LED_W    = 10;     // C12 [V4.2] WS2812B strip width (office case LED_W)
LED_CH   = 12;     // C12 [V4.2] light channel width (office case LED_CH = W stroke)
RC       = 29;   CH_W = LED_CH;  WIN = LED_CH;   // C12: channel 13 -> 12, visible halo 5 -> 12 (as the office case W)
TAB_R    = 43;   TAB_ANG = [30, 150, 270];
C_TABS   = [for (a=TAB_ANG) [TAB_R*cos(a), TAB_R*sin(a)]];
C_TABJ   = [for (a=TAB_ANG) [36*cos(a), 36*sin(a)]];
CAP_POST = 8;
// C16 (the maintainer 01/11) LED-carrier screw posts in the BODY get the same M3 heat-set insert ("batente")
// as the 3 body bosses that worked: v4.2 posts were D7 with a 2.6 self-tap hole -> the insert
// (OD ~4.6) did not fit (wall would be 1.25), so the maintainer screwed straight into the plastic.
TAB_POST_D  = 9.5;     // = BOSS_D of the good points (wall 2.5 around the 4.5 insert hole)        [V4.2 ref]
TAB_INS_D   = 4.5;     // = INSERT_D, same press fit that worked on the body bosses               [V4.2 MEDIDO]
TAB_INS_L   = 5.5;     // = INSERT_L                                                               [V4.2]
TAB_OVR_D   = 3.2;     // screw overrun past the insert (M3 clearance, was the 2.6 self-tap hole)
TAB_PAD_D   = TAB_POST_D;  // carrier tab pad under the post (was D8) so the whole post face bears
// C17 (the maintainer 01/11) CAP centre post gets the same M3 brass insert: D8 + 2.6 self-tap -> D9.5,
// insert hole 4.5 x 5.5 (+0.5 chamfer) at the post's FREE (lower) end, 3.2 overrun above it.
// The insert goes in from below with the cap upside down (before assembly); the M3 screw comes
// from under the carrier floor through its centre hole (3.4).
CAP_POST_D  = TAB_POST_D;   // 9.5 (was CAP_POST = 8)
MIC_TOUCH_ON = true;   // C25: mic touch pad on the cap + wire hole in the carrier (false = v1.7 cap/carrier)
CAP_SKIN    = MIC_TOUCH_ON ? 2.0 : 0.8;   // material left on the visible cap top above the overrun hole (C25: 2.0 under the centred mic glyph)

// ---------- Mics INMP441 round, bottom port (C10, ported from v4.2) ----------
MIC_D    = 15.0;   // [V4.2 MEDIDO] 14-15 mm
MIC_T    = 1.6;
MIC_FIT  = 0.55;   // v1.6 C22: mic pocket per-side clearance (was FIT 0.35), easier insertion
MIC_POCKET = MIC_D + 2*MIC_FIT;
MIC_RIB_D= 14.6;
MIC_R    = 48;     // C10: pocket centre radius (clears carrier r<=37.2 and wall r>=57.8 over the slide)
MIC_A0   = 52.4;   // C13: angle of the +X mic: BACK side (+Y), opposite the speaker (generic: front, y=-42)
MIC_HOLE = 1.8;
SEAL_ID  = 4.5;  SEAL_OD = 8.0;  SEAT_H = 2.2;  LEDGE_R0 = 6.0;   // v1.6 C22: SEAT_H was 1.2 (mic-only: board 1.0 deeper -> solder/pin-stub room on the port side)
MIC_HDR_R   = MIC_D/2 - 1.3;
TIP_RECESS  = [9.0, 3.6];
MIC_SLIDE   = 6.5;  MIC_LIP_X = 6.4;  MIC_LIP_T = 1.0;  MIC_LIP_END = 2.3;  MIC_SL_CLR = 0.35;   // v1.6 C22: was 0.15 (vertical slack under the slide lips)
MIC_FR_H = SEAT_H + MIC_T + MIC_SL_CLR + MIC_LIP_T + 0.5;
MIC_FREE = 16;
function mic_c(s)   = [s*MIC_R*cos(MIC_A0), MIC_R*sin(MIC_A0)];
function mic_ang(s) = let(sg = MIC_A0 < 0 ? -1 : 1) s>0 ? MIC_A0+sg*90 : sg*90-MIC_A0;   // tangential slide toward the centre line

// ---------- Speaker 40 mm ----------
SPK_D    = 40.8;   // C11 [V4.2] (generic 41.6)
SPK_RIM = 3.4;  SPK_OPEN = 34; SPK_REAR = 37;
SPK_DEPTH= 22;
SPK_Y    = -51;   SPK_Z = 25;
// C19 speaker keepers [V4.2 SPK_KEEP], lost in the v1 port (generic never had them): two fingers hang
// from the top in the rim-slot plane and stop KEEP_GAP above the rim, so the speaker cannot lift/rattle.
SPK_OD   = 40.0;  SPK_FIT = 0.4;     // [V4.2 MEDIDO] rim OD; speaker centre sits SPK_FIT low in the U slot
SPK_KEEP = true;  KEEP_X = [10, 15];  KEEP_GAP = 0.4;  KEEP_T = 3.0;   // [V4.2] (KEEP_T = v4.2 SPK_RIM-0.4)
GR_HOLE  = 4.2;   GR_PITCH = 6.0; GR_ANG = 26; GR_ROWS = 5;

// ---------- ESP32-S3 board: YD-ESP32-S3 (VCC-GND Studio), N16R8, 2x USB-C ----------
ESP_LEN_M = 57.1;  // [MEDIDO] pin/rear edge -> front of the USB-C connectors (published: 57.15 x 27.94)
USB_PROTR = 0.3;   // [ESTIMATE] USB-C mouth past the PCB edge (published outline 57.15 ~= 57.1 -> ~0)
ESP_LEN   = ESP_LEN_M - USB_PROTR;   // PCB length used for the stops
ESP_WID   = 28.4;  // [MEDIDO] +/-0.5 (published 27.94)
ESP_T     = 1.6;   // [ESTIMATE] PCB thickness (typical, NOT measured)
ANT_W     = 18.2;  // [MEDIDO] antenna (module) band width
ANT_L     = 64.1 - ESP_LEN_M;        // 7.0 [MEDIDO derived] antenna overhang behind the PCB
MOD_L_ON  = 18.5;  // [ESTIMATE] module length lying on the PCB (WROOM-1 25.5 - 7.0)
MOD_TOTAL = 3.1;   // [ESTIMATE] module thickness below the devkit PCB (WROOM-1: 3.1-3.2 incl. its PCB)
MOD_PCB   = 0.8;   // [ESTIMATE] module PCB (the antenna overhang is this PCB, no shield)
ESP_H_USB = 4.4;   // [MEDIDO] PCB + USB-C
USB_RH_REAL = ESP_H_USB - ESP_T;     // 2.8 derived (NOT measured directly)
USB_W_REAL  = 9.4; // [MEDIDO] each receptacle
USB_PAIR_M  = 20.7;// [MEDIDO] both receptacles outside-to-outside
USB_PITCH_M = USB_PAIR_M - USB_W_REAL;   // 11.3
// --- COM opening: copied from v4.2 (fit confirmed by the maintainer), do not recalc from photos ---
USB_W    = 9.0;    // [V4.2] frame = USB_W + 2*USB_TOL = 9.6
USB_RH   = 3.4;    // [V4.2] frame height = 3.4 + 0.6 = 4.0, centred PCB top + 1.7
USB_TOL  = 0.3;    // [V4.2]
USB_RL   = 7.35;
USB_Y    = -6.0;   // [V4.2] COM/UART port centre (USB_MAIN = -1 in v4.2)
USB2_Y   = USB_Y + USB_PITCH_M;      // native USB port centre from the measured pitch (+5.3)
USB2_FRAME_W = 10.6;                 // generous 2nd frame (real 9.4 + 0.6/side): never blocks the board
PLUG_W   = 12.5; PLUG_H = 7.0;       // [V4.2]
OM_W = PLUG_W; OM_H = PLUG_H; OM_TOL = FIT;
OW = OM_W + 2*OM_TOL; OH = OM_H + 2*OM_TOL;   // 13.2 x 7.7 [V4.2]
ESP_END_X= 52;     // [V4.2] x of the PCB front (USB) edge
BH_GAP   = 0.3;    // [V4.2] PCB edge -> bulkhead (front stop)
BH_X0    = ESP_END_X + BH_GAP;
SLOT_T   = 1.0;  FUN_CH = 1.2;       // [V4.2]
X0       = ESP_END_X - ESP_LEN;      // rear (pin) edge of the PCB = -4.8
// --- vertical stack ---
PIN_LEN  = 12.0; PIN_STUB_UP = 1.4;  // [V4.2 MEDIDO] headers soldered DOWN
PIN_DOWN = PIN_LEN - ESP_T - PIN_STUB_UP;   // 9.0
HDR_PL   = 2.5;  DUP_L = 14.0;
WIRE_FREE= 20.5;                     // [V4.2]
ESP_RAIL = PIN_DOWN + WIRE_FREE;     // 29.5 [V4.2]
// C15: the board is mounted UPSIDE DOWN (components, module and USB-C facing DOWN, silk/solder up),
// as the maintainer did in the v4.2 office case. In v4.2 the USB-C shells rested on the rails (z 32.5) and sat ~1.3 mm
// under the frame; the maintainer glued a 1.5 mm toothpick UNDER THE USB CONNECTORS (not under the module).
ZP_V42   = BT + ESP_RAIL;                  // 32.5  v4.2 rail top = where the USB-C shells rested
SEAT_RAISE = 1.5;  // C15 [MEDIDO, the maintainer] toothpick under the USB-C connectors -> support pads 1.5 higher
REAR_EXTRA = 0.0;  // C15 [the maintainer] nothing extra under the module end
USB_SUP_Z = ZP_V42 + SEAT_RAISE;           // 34.0  top of the pads under the USB-C shells
ZP       = USB_SUP_Z + USB_RH_REAL;        // 36.8  PCB COMPONENT face (bottom face of the flipped board)
RAIL_TOP = ZP - MOD_TOTAL + REAR_EXTRA;    // 33.7  rails carry the module shield -> board level
RAIL_RELIEF = 2.0;                         // rails 2 mm lower outside the module (SMD parts under the flipped board)
USB_ZC   = ZP_V42 + ESP_T + USB_RH/2;      // 35.8  opening centre = v4.2 absolute height (fit confirmed with the toothpick)
USB_ZC_REAL = ZP - USB_RH_REAL/2;          // 35.4  real connector centre (derived)
HDR_N    = 22;                       // 44-pin board
ESP_PINS = 12.7;                     // [ESTIMATE] row centre y (0.1" grid; photo estimate ~12)
HDR_X0   = ESP_END_X - ESP_LEN/2 - HDR_N*2.54/2;
HDR_X1   = ESP_END_X - ESP_LEN/2 + HDR_N*2.54/2;
WIRE_BEND= PIN_DOWN + WIRE_FREE - HDR_PL - DUP_L;
BH_SPAN  = 18.2;
BH_Y     = [-BH_SPAN, BH_SPAN];
BH_ZT    = USB_ZC + OM_H/2 + 4;
// --- rear stop (C5) ---
STOP_GAP = 0.25;   // board rear edge -> stop face
STOP_T   = 5.0;    // wall thickness along x
STOP_Y   = ESP_WID/2 + FIT + 1.8;    // half width (meets the side fences) = 16.35
ANT_KEEP = ANT_W/2 + 1.0;            // 10.1: side blocks only outside the antenna band
STOP_TOP = ZP + ESP_T - 0.4;         // side blocks touch the PCB edge 1.2 mm high
TIE_TOP  = ZP - MOD_PCB - 2.0;       // tie beam 2 mm under the (downward) antenna overhang, no contact
BUTT_W   = 5.0;  BUTT_L = 13.0;  FIL_R = 3.0;
// --- module-end support rib (C6) ---
USB_PAD_L = 5.5; USB_PAD_W = 7.0;    // C15 pads under each USB-C shell (length along x, width)
// --- clamp bar (C7) ---
CL_X     = X0 + 15;                  // [V4.2] over the shield, >=15 mm from the antenna
CL_BW    = 4.6;  CL_T = 4.0;  CL_PAD = 1.0;
CL_ZB    = ZP + ESP_T + PIN_STUB_UP + 0.4;   // C15: bar clears the solder stubs on the (upward) back side
CL_NOSE  = CL_ZB - (ZP + ESP_T + CL_PAD - 0.4);  // centre nose presses the PCB back through a 1 mm EVA pad
CL_NOSE_Y = 9.0;                     // nose half length (stays inside the pin rows at +/-12.7)
CL_PY    = 22;                       // [V4.2]
CL_PD    = 10.0; CL_FLARE = 16;

// --- C23 (the maintainer 10/11, v1.7) side-fence reinforcement: same contact faces, thicker + fused ---
FENCE_REINF = true;
FEN_T    = 3.6;    // fence thickness in the weak (Y) direction: 1.8 -> 3.6 (9 x 0.4 mm lines), grown OUTWARD only
FEN_FIL  = 4.0;    // 45 deg root fillet/gusset at the floor (outward, and along X on the free end)
FEN_BH_OV= 1.0;    // front fence fused into the USB bulkhead (fills the 0.3 gap + 1.0 overlap)
module fence_reinf(xs) {
    yi = ESP_WID/2 + FIT;                 // 14.55 inner (board) face: UNCHANGED
    yo = yi + FEN_T;                      // 18.15 (bulkhead half-width is 18.2)
    zt = ZP + ESP_T + 1.2;                // 39.6 top: UNCHANGED
    xf0 = ESP_END_X - 3.4;                // 48.6 front fence start: UNCHANGED
    xr1 = xs + STOP_T + STOP_GAP + 3;     // -1.8 rear fence end: UNCHANGED (mic bundle starts at x -1.5)
    intersection() {   // clipped like the bulkhead to RI-CLR (keeps CLR 0.3 to the body wall)
    cylinder(r=RI-CLR, h=H);
    for (sy=[-1,1]) mirror([0, sy>0 ? 0 : 1, 0]) {
        // front: 3.4 x 1.8 free post -> (3.4+0.3+1.0) x 3.6 block fused into the bulkhead
        translate([xf0, yi, BT-eps]) cube([BH_X0 + FEN_BH_OV - xf0, FEN_T, zt-BT]);
        // rear: 1.8 thick fin -> 3.6, full length, merged with the stop block
        translate([xs, yi, BT-eps]) cube([xr1 - xs, FEN_T, zt-BT]);
        // 45 deg root gussets outward (y > yo), low, on both fences
        for (xr=[[xf0, BH_X0 + FEN_BH_OV], [xs, xr1]]) hull() {
            translate([xr[0], yo-eps, BT-eps]) cube([xr[1]-xr[0], eps, FEN_FIL]);
            translate([xr[0], yo-eps, BT-eps]) cube([xr[1]-xr[0], FEN_FIL, eps]);
        }
        // 45 deg root fillet on the free X end of each fence (toward the board centre, low, outside the board width)
        hull() { translate([xf0-FEN_FIL, yi, BT-eps]) cube([FEN_FIL, FEN_T, eps]); translate([xf0-eps, yi, BT-eps]) cube([eps, FEN_T, FEN_FIL]); }
        hull() { translate([xr1, yi, BT-eps]) cube([FEN_FIL, FEN_T, eps]); translate([xr1, yi, BT-eps]) cube([eps, FEN_T, FEN_FIL]); }
    }
    }
}
module fence_old() for (sy=[-1,1]) for (fx=[[X0-STOP_GAP-STOP_T, STOP_T+STOP_GAP+3], [ESP_END_X-3.4, 3.4]])
    translate([fx[0], sy>0 ? ESP_WID/2+FIT : -ESP_WID/2-FIT-1.8, BT]) cube([fx[1], 1.8, ZP+ESP_T+1.2-BT]);

// ---------- MAX98357A (C8) ----------
AMP_PCB  = [18, 19];                 // [V4.2 MEDIDO]
AMP      = [AMP_PCB[0]+2*FIT, AMP_PCB[1]+2*FIT];
J1_SIDE  = +1;                       // C21 (reverts C20): J1 row (3V3 RST 4..14 5V GND) on +Y, OPPOSITE the speaker [the maintainer]
AMP_SIDE = +1;                       // C21: amp bay opposite the speaker = v1.1 spot (28,+28)
AMP_POS  = [28, AMP_SIDE*28];        // next to J1 pins 16-22 (GPIO10-13, 5V, GND at the USB end, x 35..50)
// C21 orientation: direction (deg, plan view) the HEADER edge (pins UP, jumpers) faces.
//   0 = RIGHT (+X, toward the USB/COM end and J1 pins 16-22; speaker terminal faces LEFT, -X)  [the maintainer, default]
//  -90 = toward the board (-Y, v1.1 C8; terminal toward the +Y wall)   90 = toward the wall   180 = LEFT
AMP_HDR_ANG = 0;
AMP_HDR_N = 7;  AMP_HDR_IN = 1.3;

// ======================= PUSH BUTTON (C9)  -  DRAFT until the maintainer measures the real part =======================
//  Chosen by the maintainer 2026-11-01: 12 mm latching push button, LED 3-6 V (Mercado Livre, seller TORRES).
//  Numbers from the manufacturer drawing in the listing (botao-12mm-torres-desenho.png, "Com Retencao")
//  = [DESENHO]; not measured on a real part. Change ONLY this block; body + base follow.
BTN_HOLE_D  = 12.2;  // [DESENHO] M12x0.75 thread, panel hole 12.0-12.2
BTN_FLAT    = 0;     // anti-rotation flat: 0 = round hole (drawing shows no flat/key); >0 = centre->flat
BTN_KEY_W   = 0;     // optional key notch width at 12 o'clock (0 = none)
BTN_THREAD_L= 10.6;  // [DESENHO] usable thread from the bezel base
BTN_NUT_T   = 2.5;   // [ESTIMATE] nut thickness (not in the drawing)
BTN_PANEL_T = 2.6;   // flat panel thickness at the hole (thread 10.6 - nut 2.5 => up to ~8 mm OK)
BTN_FLANGE_D= 14.0;  // [DESENHO] front bezel D14, 1.5 mm proud of the panel
BTN_NUT_D   = 16.1;  // [DESENHO] hex nut 14 A/F, 16.1 across corners
BTN_SEAT_D  = 18.0;  // flat seat for the nut on top of the inner boss
BTN_BODY_D  = 14.0;  // [ESTIMATE] body + terminal envelope behind the panel (thread 12, terminals ~13)
BTN_DEPTH   = 24.5 - BTN_PANEL_T;  // [DESENHO] 24.5 from the bezel base to the terminal tips
BTN_WIRE_L  = 10.0;  // wire + solder/crimp bend room behind the terminals (now VERTICAL, upward)
// C14: button in the BOTTOM of the base, axis vertical, pushed from below (lift the device to press)
BTN_POS     = [-38, 0];  // x,y of the hole axis: -X half, where the old SS12D00/side button was (clear zone)
BTN_BEZEL_H = 1.5;   // [DESENHO] bezel height proud of the panel
BTN_RECESS  = 1.0;   // bezel top stays this far ABOVE the bottom plane (z=0): never touches the table
BTN_NICHE_D = 19.0;  // flat niche ceiling diameter (bezel D14 + finger room); 45 deg cone to the bottom
BTN_BOSS_D  = BTN_SEAT_D + 2*2.0;   // inner boss carrying the flat nut seat
// derived (world z)
BTN_ZP0 = BTN_RECESS + BTN_BEZEL_H;      // panel underside = niche ceiling (2.5)
BTN_ZP1 = BTN_ZP0 + BTN_PANEL_T;         // panel top = nut seat (5.1)
BTN_TOP = BTN_ZP0 + 24.5;                // terminal tips (27.0)

// ---------- Screws (generic, insert hole from v4.2) ----------
BOSS_R   = 53; BOSS_D = 9.5; INSERT_D = 4.5; INSERT_L = 5.5;   // C11 [V4.2] INSERT_D 5.1 -> 4.5
CSK_D    = 6.4;
BOSS_ANG = [90, 210, 330];
SELF_TAP = 2.6;
FOOT_D   = 10.6; FOOT_T = 1.0; FOOT_R = 46;

// ---------- Side text (C1) ----------
TXT_ON    = true;
TXT_DEPTH = 0.9;    // wall left 1.3 mm
TXT_SLICE = 0.6;
F_NAME    = "Pacifico:style=Regular";
NAME      = "Friday";
NAME_ANG  = 180;  NAME_S = 16;  NAME_BASE = 30.0;

R   = D/2;  RI = R - WALL;
ZTI = H - TT;
ZCT = ZTI - LIP_T;
ZCB = ZCT - C_DEPTH - C_FLOOR;
eps = 0.01;

// ===================== 2D halo (generic) =====================
module ring2d(r0, r1) { difference() { circle(r=r1, $fn=192); circle(r=r0, $fn=192); } }
module W2d() { ring2d(RC-CH_W/2, RC+CH_W/2); }
function wpts() = [[RC,0]];

// ===================== SIDE TEXT (C1) =====================
module name2d() { translate([0, NAME_BASE]) text(NAME, size=NAME_S, font=F_NAME, halign="center"); }
module wrap_cut(ang, halfw) {
    n = ceil(2*halfw/TXT_SLICE);
    for (i=[0:n-1]) let(u = -halfw + (i+0.5)*TXT_SLICE)
        rotate([0,0, ang + u/R*180/PI]) translate([R-TXT_DEPTH,0,0]) rotate([90,0,90])
            linear_extrude(TXT_DEPTH+1.5)
                intersection() { translate([-u,0]) children(); translate([-TXT_SLICE/2-0.02, -1]) square([TXT_SLICE+0.04, H+2]); }
}
module side_text() { wrap_cut(NAME_ANG, 33) name2d(); }

// ===================== PUSH BUTTON (C9) =====================
// C14: vertical hole in the base floor, bezel down inside a niche, nut on an inner boss
module btn_hole2d() {
    difference() {
        circle(d=BTN_HOLE_D, $fn=64);
        if (BTN_FLAT > 0) translate([BTN_FLAT, -BTN_HOLE_D]) square([BTN_HOLE_D, 2*BTN_HOLE_D]);
    }
    if (BTN_KEY_W > 0) translate([-BTN_KEY_W/2, 0]) square([BTN_KEY_W, BTN_HOLE_D/2 + 1.2]);
}
module btn_boss() translate([BTN_POS[0], BTN_POS[1], BT-eps]) {      // flat nut seat at z = BTN_ZP1
    cylinder(d=BTN_BOSS_D, h=BTN_ZP1-BT+eps, $fn=64);
    cylinder(d1=BTN_BOSS_D+2*(BTN_ZP1-BT), d2=BTN_BOSS_D, h=BTN_ZP1-BT+eps, $fn=64);   // 45 deg skirt
}
module btn_cut() translate([BTN_POS[0], BTN_POS[1], 0]) {
    translate([0,0,-1]) linear_extrude(BTN_ZP1+2) btn_hole2d();                          // through hole
    translate([0,0,-eps]) cylinder(d1=BTN_NICHE_D+2*BTN_ZP0, d2=BTN_NICHE_D, h=BTN_ZP0+eps, $fn=64);  // niche (45 deg)
    translate([0,0,-1]) cylinder(d=BTN_NICHE_D+2*BTN_ZP0, h=1+eps, $fn=64);
}
// keep-out above the panel: nut + wrench, body + terminals + vertical wire run
module btn_keepout() translate([BTN_POS[0], BTN_POS[1], BTN_ZP1+0.05]) {
    cylinder(d=BTN_NUT_D+1, h=BTN_NUT_T+1.5, $fn=48);
    cylinder(d=BTN_BODY_D+2, h=BTN_TOP-BTN_ZP1+BTN_WIRE_L, $fn=48);
}
module btn_dummy() translate([BTN_POS[0], BTN_POS[1], 0]) {
    translate([0,0,BTN_ZP1]) cylinder(d=BTN_BODY_D-1, h=BTN_TOP-BTN_ZP1, $fn=48);
    translate([0,0,BTN_ZP1]) cylinder(d=BTN_NUT_D, $fn=6, h=BTN_NUT_T);
    translate([0,0,BTN_RECESS]) cylinder(d=BTN_FLANGE_D, h=BTN_BEZEL_H-0.02, $fn=48);
    translate([0,0,BTN_RECESS-0.01]) cylinder(d=9, h=0.3, $fn=32);
}
// table plane + EVA feet: nothing of the button may reach z <= 0
module table_env() translate([-80,-80,-10]) cube([160,160,10]);

// ===================== BODY =====================
module grille() {
    for (r=[0:GR_ROWS-1]) {
        z = SPK_Z + (r-(GR_ROWS-1)/2)*GR_PITCH*0.6;
        n = (r%2==0) ? 7 : 6;
        for (k=[0:n-1]) {
            a = -90 + (k-(n-1)/2)*(2*GR_ANG/6.5);
            rotate([0,0,a]) translate([R-WALL/2, 0, z])
              rotate([0,90,0]) rotate([0,0,45])
                cube([GR_HOLE/sqrt(2),GR_HOLE/sqrt(2),WALL+2], center=true);
        }
    }
}
module mic_pocket2d(r) hull() { circle(r=r, $fn=64); translate([MIC_SLIDE,0]) circle(r=r, $fn=64); }
module mic_frame(s) {   // [V4.2] mic_frame, re-placed (C10)
    c = mic_c(s);
    translate([c[0], c[1], ZTI]) intersection() {
        rotate([0,0,mic_ang(s)]) union() {
            translate([0,0,-SEAT_H]) difference() { cylinder(d=SEAL_OD, h=SEAT_H+eps, $fn=48); translate([0,0,-1]) cylinder(d=SEAL_ID, h=SEAT_H+2, $fn=40); }
            translate([0,0,-SEAT_H]) difference() {
                cylinder(d=MIC_POCKET+eps, h=SEAT_H+eps, $fn=64);
                translate([0,0,-1]) cylinder(r=LEDGE_R0, h=SEAT_H+2, $fn=64);
                translate([MIC_HDR_R-TIP_RECESS[1]/2, -TIP_RECESS[0]/2, -1]) cube([MIC_SLIDE+10, TIP_RECESS[0], SEAT_H+2]);
            }
            translate([0,0,-MIC_FR_H]) linear_extrude(MIC_FR_H+eps) difference() { mic_pocket2d(MIC_POCKET/2+1.6); mic_pocket2d(MIC_POCKET/2); }
            zl = -(SEAT_H + MIC_T + MIC_SL_CLR + MIC_LIP_T);
            for (sv=[-1,1]) intersection() {
                translate([-MIC_POCKET/2-1, sv>0 ? MIC_LIP_X : -MIC_POCKET/2-2, zl]) cube([MIC_POCKET/2+1+MIC_LIP_END, MIC_POCKET/2+2-MIC_LIP_X, MIC_LIP_T]);
                translate([0,0,zl-1]) linear_extrude(MIC_LIP_T+2) mic_pocket2d(MIC_POCKET/2+0.5);
            }
        }
        translate([-c[0],-c[1],-ZTI]) cylinder(r=RI, h=H);
    }
}
function keep_z() = SPK_Z - SPK_FIT + sqrt(pow(SPK_OD/2,2) - pow(KEEP_X[0],2)) + KEEP_GAP;
module spk_keepers() {   // C19 [V4.2]
    for (s=[-1,1]) translate([s>0 ? KEEP_X[0] : -KEEP_X[1], SPK_Y+1.5+0.2, keep_z()])
        cube([KEEP_X[1]-KEEP_X[0], KEEP_T, ZTI-keep_z()+eps]);
}

// ===================== v1.7-touch (C24): capacitive touch markings, direction B (port of office case v4.3-touchB) =====================
// All markings are DEBOSSED (the body prints top-down, raised marks on the top would need support).
// Outside: groove T_GROOVE deep (finger guide), icons T_ICON deeper (paint / black PLA inlay 0.3 mm).
// Inside : copper-tape pockets (open to the cavity, no through hole) thin the PLA over the pads to ~1.6 mm.
// Slider = 2 complementary copper triangles (GPIO1 wide at '-', GPIO2 wide at '+'), mic = copper disc (GPIO14).
// Friday adaptations vs office case: H70 -> slider z 52; top face band between the halo window (r 35) and the chamfer (r 58)
// is only 23 mm wide, and the carrier screw post at 270 deg (r 43) sits where the office case dish was -> dish D20 moved to
// MIC_ANG -60 deg (front-right, between the 270 deg post and the 330 deg boss), r 47. Speaker keepers (|x| 10..15,
// y -49.5..-46.5) and the mic frames (+Y) are clear.
TOUCH_ON    = true;
T_GROOVE    = 0.5;    // slider groove / mic dish
T_ICON      = 0.3;    // icons go this much deeper than the groove / dish
T_DISH      = 0.4;    // mic dish depth
T_PK_WALL   = 0.6;    // inner pocket depth in the 2.2 mm wall  -> 1.6 mm left
T_PK_TOP    = 1.4;    // inner pocket depth in the 3.0 mm top   -> 1.6 mm left
B_TH0       = -90;    // slider centre angle (front = -Y, the speaker-grille side)
B_ZC        = 52;     // slider centre height (grille top ~34, carrier floor 52.4 is at r<=37, chamfer starts 68)
B_HALF      = 26;     // arc half length between the end-cap centres (mm along the wall)
B_H         = 7.6;    // groove width (z)
B_PK_H      = B_H + 1.0;     // pocket height
B_TAIL_U    = 22;     // tape-tail channels hang down from the pocket at u = +/-B_TAIL_U
B_TAIL_W    = 3.0;  B_TAIL_L = 8;
// C25: mic touch at the CENTRE of the top, on the CAP (cap-local coords: origin = cap underside, top face at z = TT)
MIC_GLYPH_ROT = -90;   // glyph 'up' (capsule) -> +X: upright when read from -X, the side where "Friday" (180 deg) faces the room
MIC_DISH_R  = 13;      // dish D26 (cap visible disc is D45.4)
MIC_PAD_R   = 12;      // copper annulus outer radius
MIC_PAD_R0  = 5.8;     // annulus inner radius: keeps the screw post (r 4.75) solid under the cap top (print support / strength)
MIC_WIRE_Y  = 9;       // wire hole in the carrier floor at (0, MIC_WIRE_Y), inside the annulus (r 5.8..12)
MIC_WIRE_D  = 4.0;
MIC_STYLE   = "dish";   // "dish" = full shallow dish (needs a ~20 mm bridge in the first 0.4 mm when printed top-down)  |  "ring" = 0.9 mm ring outline, no big bridge
MIC_RING_W  = 0.9;
function ang_u(u) = B_TH0 + u/R*180/PI;
// annular sector of a stadium (u in -uh..uh), height h around z=zc, radii r0..r1; caps are radial cylinders clipped to the same annulus
module wall_stadium(uh, zc, h, r0, r1) {
    rotate([0,0,ang_u(-uh)]) rotate_extrude(angle=ang_u(uh)-ang_u(-uh), $fn=360) translate([r0, zc-h/2]) square([r1-r0, h]);
    for (s=[-1,1]) intersection() {
        rotate_extrude($fn=360) translate([r0, zc-h/2]) square([r1-r0, h]);
        rotate([0,0,ang_u(s*uh)]) translate([r0-1, 0, zc]) rotate([0,90,0]) cylinder(r=h/2, h=r1-r0+2, $fn=48);
    }
}
// flat 2D art (t = tangent, v = vertical) extruded radially from r=Rb to R+1.5 at wall position u
module wall_art(u, zc, Rb) rotate([0,0,ang_u(u)]) translate([Rb,0,zc]) rotate([90,0,90]) linear_extrude(R+1.5-Rb) children();
module icon_minus() square([4.8,1.5], center=true);
module icon_plus()  { square([4.8,1.5], center=true); square([1.5,4.8], center=true); }
module arrow_head(dir) polygon(dir>0 ? [[1.6,0],[-1.6,2.0],[-1.6,-2.0]] : [[-1.6,0],[1.6,2.0],[1.6,-2.0]]);
// microphone glyph (capsule + U holder + stem + base), centred, ~11.4 x 12.8 mm; up = +Y (reads upright from the front)
module mic_glyph() translate([0,-0.6]) {
    hull() { translate([0,5.0]) circle(r=2.2,$fn=32); translate([0,2.2]) circle(r=2.2,$fn=32); }
    intersection() { difference() { translate([0,3.6]) circle(r=5.7,$fn=64); translate([0,3.6]) circle(r=4.4,$fn=64); } translate([-9,-9]) square([18,12.6]); }
    translate([-0.65,-4.6]) square([1.3,2.6]);
    translate([-3.3,-5.9]) square([6.6,1.3]);
}
module touch_outer() {   // everything cut into the OUTSIDE (the groove, icons, dish)
    wall_stadium(B_HALF, B_ZC, B_H, R-T_GROOVE, R+1);
    wall_art(-20.5, B_ZC, R-T_GROOVE-T_ICON) icon_minus();
    wall_art( 20.5, B_ZC, R-T_GROOVE-T_ICON) icon_plus();
    // double arrow: shaft = annular band 1.2 mm high, heads at +/-10.9
    rotate([0,0,ang_u(-9.3)]) rotate_extrude(angle=ang_u(9.3)-ang_u(-9.3), $fn=360) translate([R-T_GROOVE-T_ICON, B_ZC-0.6]) square([T_ICON+T_GROOVE+1, 1.2]);
    wall_art( 10.9, B_ZC, R-T_GROOVE-T_ICON) arrow_head( 1);
    wall_art(-10.9, B_ZC, R-T_GROOVE-T_ICON) arrow_head(-1);
}
module touch_inner() {   // copper-tape pockets on the INSIDE (open to the cavity), + tape-tail channels
    wall_stadium(B_HALF, B_ZC, B_PK_H, RI-1, RI+T_PK_WALL);
    for (s=[-1,1]) rotate([0,0,ang_u(s*B_TAIL_U)]) translate([RI-1, -B_TAIL_W/2, B_ZC-B_PK_H/2-B_TAIL_L]) cube([1+T_PK_WALL, B_TAIL_W, B_TAIL_L+1]);
}
module touch_cuts() { touch_outer(); touch_inner(); }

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
            for (a=BOSS_ANG) rotate([0,0,a]) intersection() {
                translate([0,0,BT]) cylinder(r=R-1, h=ZTI-BT);
                hull() {
                    translate([BOSS_R,0,BT]) cylinder(d=BOSS_D, h=ZTI-BT);
                    translate([RI+1,0,BT]) cylinder(d=BOSS_D+2, h=ZTI-BT);
                }
            }
            for (t=C_TABS) translate([t[0],t[1],ZCB+C_FLOOR]) cylinder(d=TAB_POST_D, h=ZTI-ZCB-C_FLOOR+eps, $fn=48);   // C16 (was d=7)
            for (s=[-1,1]) mic_frame(s);
            if (SPK_KEEP) spk_keepers();   // C19
        }
        translate([0,0,ZTI-1]) cylinder(r=RC+WIN/2, h=TT+2, $fn=192);
        for (s=[-1,1]) let(c=mic_c(s)) translate([c[0], c[1], ZTI-SEAT_H-1]) cylinder(d=MIC_HOLE, h=TT+SEAT_H+2, $fn=24);
        grille();
        if (TXT_ON) side_text();
        for (a=BOSS_ANG) rotate([0,0,a]) translate([BOSS_R,0,BT-eps]) { cylinder(d=INSERT_D, h=INSERT_L+eps, $fn=40); cylinder(d1=INSERT_D+1, d2=INSERT_D, h=0.5, $fn=40); }
        for (t=C_TABS) translate([t[0],t[1],ZCB+C_FLOOR-eps]) {   // C16: insert from below, like the body bosses
            cylinder(d=TAB_INS_D, h=TAB_INS_L+eps, $fn=40);
            cylinder(d1=TAB_INS_D+1, d2=TAB_INS_D, h=0.5, $fn=40);
            cylinder(d=TAB_OVR_D, h=ZTI-ZCB-C_FLOOR-0.6, $fn=24);
        }
        usb_port_cut(USB_Y);   // COM only [V4.2]
        if (TOUCH_ON) touch_cuts();   // C24 (v1.7-touch)
    }
}

// ===================== DIFFUSER / CAP / CARRIER (generic, unchanged) =====================
module diffuser() {
    linear_extrude(LIP_T) ring2d(RC-CH_W/2-LIP_W, RC+CH_W/2+LIP_W);
    translate([0,0,LIP_T-eps]) linear_extrude(TT+eps) ring2d(RC-WIN/2, RC+WIN/2-CLR);
}
CAP_Z = ZTI;
module cap() {
    difference() {
        union() {
            cylinder(r=RC-WIN/2-CLR, h=TT, $fn=192);
            translate([0,0,-(CAP_Z-ZCB-C_FLOOR)]) cylinder(d=CAP_POST_D, h=CAP_Z-ZCB-C_FLOOR+eps, $fn=48);   // C17 (was d=8)
        }
        translate([0,0,-(CAP_Z-ZCB-C_FLOOR)-eps]) {   // C17: brass insert from below, same as body bosses / C16
            cylinder(d=TAB_INS_D, h=TAB_INS_L+eps, $fn=40);
            cylinder(d1=TAB_INS_D+1, d2=TAB_INS_D, h=0.5, $fn=40);
            cylinder(d=TAB_OVR_D, h=CAP_Z-ZCB-C_FLOOR+TT-CAP_SKIN, $fn=24);
        }
        if (MIC_TOUCH_ON) cap_touch_cuts();   // C25
    }
}
// C25: mic touch area on the cap, cap-local coords (underside z=0, top z=TT)
module cap_touch_cuts() {
    // outside (top face): dish or ring + glyph, all debossed
    translate([0,0,TT-T_DISH]) difference() {
        cylinder(r=MIC_DISH_R, h=T_DISH+1, $fn=96);
        if (MIC_STYLE=="ring") translate([0,0,-1]) cylinder(r=MIC_DISH_R-MIC_RING_W, h=T_DISH+3, $fn=96);
    }
    translate([0,0,TT-T_DISH-T_ICON]) linear_extrude(T_DISH+T_ICON+1) rotate([0,0,MIC_GLYPH_ROT]) mic_glyph();
    // inside (underside): copper annulus pocket, open to the cavity, post stays solid
    translate([0,0,-eps]) difference() {
        cylinder(r=MIC_PAD_R, h=T_PK_TOP+eps, $fn=96);
        translate([0,0,-1]) cylinder(r=MIC_PAD_R0, h=T_PK_TOP+3, $fn=96);
    }
}
module carrier() {
    h = C_FLOOR + C_DEPTH;
    difference() {
        union() {
            linear_extrude(h) ring2d(RC+CH_W/2, RC+CH_W/2+LIP_W+0.2);
            linear_extrude(h) ring2d(RC-CH_W/2-LIP_W-0.2, RC-CH_W/2);
            cylinder(r=RC+CH_W/2+LIP_W+0.2, h=C_FLOOR, $fn=192);
            for (i=[0:len(C_TABS)-1]) hull() {
                translate([C_TABS[i][0],C_TABS[i][1],0]) cylinder(d=TAB_PAD_D, h=C_FLOOR, $fn=48);   // C16 (was d=8)
                translate([C_TABJ[i][0],C_TABJ[i][1],0]) cylinder(d=6, h=C_FLOOR);
            }
        }
        translate([0,0,C_FLOOR]) linear_extrude(h) W2d();
        translate([0,0,-1]) cylinder(d=3.4, h=C_FLOOR+2, $fn=24);
        if (MIC_TOUCH_ON) translate([0,MIC_WIRE_Y,-1]) cylinder(d=MIC_WIRE_D, h=C_FLOOR+2, $fn=32);   // C25: GPIO14 wire to the cap pad
        for (t=C_TABS) translate([t[0],t[1],-1]) cylinder(d=3.4, h=C_FLOOR+2, $fn=24);
        p = wpts();
        translate([p[0][0]-5, p[0][1]-1.75, -1]) cube([10, 3.5, C_FLOOR+2]);
    }
}

// ===================== BASE =====================
module esp_cradle() {
    // rails under the board between the header rows [V4.2 positions]; C15: they carry the module shield
    for (sy=[-1,1]) translate([X0+0.5, sy*6-1.5, BT-eps]) cube([ESP_LEN-1.5, 3, RAIL_TOP-RAIL_RELIEF-BT+eps]);   // low: clears parts under the board (C20/C21: continuous again)
    for (sy=[-1,1]) translate([X0+0.5, sy*6-1.5, BT-eps]) cube([MOD_L_ON-1, 3, RAIL_TOP-BT+eps]);                // full height only under the module shield
    translate([X0+25, -7.5, BT-eps]) cube([3, 15, 8]);
    // C15 support pads under the two USB-C shells (replace the 1.5 mm toothpick), behind the bulkhead
    for (y=[USB_Y, USB2_Y]) hull() {
        translate([ESP_END_X-0.6-USB_PAD_L, y-USB_PAD_W/2, USB_SUP_Z-1]) cube([USB_PAD_L, USB_PAD_W, 1]);
        translate([ESP_END_X-0.6-USB_PAD_L, y-USB_PAD_W/2+1, BT-eps]) cube([USB_PAD_L, USB_PAD_W-2, 1]);
    }
    // C5 rear stop: side blocks (contact), tie beam under the antenna band, buttresses, fillets
    xs = X0 - STOP_GAP - STOP_T;
    for (sy=[-1,1]) translate([xs, sy>0 ? ANT_KEEP : -STOP_Y, BT-eps]) cube([STOP_T, STOP_Y-ANT_KEEP, STOP_TOP-BT+eps]);
    translate([xs, -STOP_Y, BT-eps]) cube([STOP_T, 2*STOP_Y, TIE_TOP-BT+eps]);
    for (sy=[-1,1]) let(yc = sy*(ANT_KEEP+STOP_Y)/2) hull() {
        translate([xs, yc-BUTT_W/2, BT-eps]) cube([STOP_T, BUTT_W, STOP_TOP-BT-1]);
        translate([xs-BUTT_L+1, yc-BUTT_W/2, BT-eps]) cube([1, BUTT_W, 1.5]);
    }
    // fillet wall/floor behind the stop (r = FIL_R)
    translate([xs-FIL_R, -STOP_Y, BT-eps]) difference() {
        cube([FIL_R+eps, 2*STOP_Y, FIL_R]);
        translate([0,-1,FIL_R]) rotate([-90,0,0]) cylinder(r=FIL_R, h=2*STOP_Y+2, $fn=24);
    }
    // side fences (Y location) [V4.2], rear ones merged with the stop
    for (sy=[-1,1]) for (fx=[[xs, STOP_T+STOP_GAP+3], [ESP_END_X-3.4, 3.4]])
        translate([fx[0], sy>0 ? ESP_WID/2+FIT : -ESP_WID/2-FIT-1.8, BT-eps])
            cube([fx[1], 1.8, ZP+ESP_T+1.2-BT]);
    if (FENCE_REINF) fence_reinf(xs);   // C23 (v1.7)
    // C7 clamp posts: flare + webs
    for (sy=[-1,1]) translate([CL_X, sy*CL_PY, BT-eps]) {
        cylinder(d=CL_PD, h=CL_ZB-BT+eps);
        cylinder(d1=CL_FLARE, d2=CL_PD, h=5);
    }
    for (sy=[-1,1]) translate([CL_X-1.5, sy>0 ? CL_PY : -CL_PY-8, BT-eps]) cube([3, 8, 12]);           // outward web
    for (sy=[-1,1]) hull() {                                                                          // web to the stop
        translate([CL_X-CL_PD/2+0.5, sy*CL_PY-1.5, BT-eps]) cube([1, 3, 12]);
        translate([xs, sy*(STOP_Y-1.5)-1.5, BT-eps]) cube([1, 3, 12]);
    }
}
module usb_bulkhead() {   // [V4.2]
    intersection() {
        translate([BH_X0, BH_Y[0], BT-eps]) cube([R, BH_Y[1]-BH_Y[0], BH_ZT-BT]);
        cylinder(r=RI-CLR, h=H);
    }
}
module usb_frame_cut(y, w=USB_W+2*USB_TOL) {
    translate([BH_X0-1, y-w/2, USB_ZC-USB_RH/2-USB_TOL]) cube([SLOT_T+1+eps, w, USB_RH+2*USB_TOL]);
}
module usb_recess_cut(y) {   // [V4.2] straight recess + funnel only at the outer face
    xo = sqrt(R*R - y*y);
    translate([BH_X0+SLOT_T, y-OW/2, USB_ZC-OH/2]) cube([xo-BH_X0-SLOT_T+1, OW, OH]);
    hull() {
        translate([xo-FUN_CH, y-OW/2, USB_ZC-OH/2]) cube([eps, OW, OH]);
        translate([xo+1, y-OW/2-FUN_CH-1, USB_ZC-OH/2-FUN_CH-1]) cube([eps, OW+2*FUN_CH+2, OH+2*FUN_CH+2]);
    }
}
module usb_port_cut(y) { usb_frame_cut(y); usb_recess_cut(y); }
module usb2_base_cut() { usb_frame_cut(USB2_Y, USB2_FRAME_W); usb_recess_cut(USB2_Y); }
module clamp() {   // [V4.2]
    difference() {
        hull() for (sy=[-1,1]) translate([CL_X, sy*CL_PY, 0]) {
            cylinder(d=CL_PD, h=CL_T); translate([-CL_BW/2, -0.1, 0]) cube([CL_BW, 0.2, CL_T]); }
        for (sy=[-1,1]) translate([CL_X, sy*CL_PY, -1]) {
            cylinder(d=3.4, h=CL_T+2, $fn=24);
            translate([0,0,CL_T+1-(CSK_D-3.2)/2]) cylinder(d1=3.2, d2=CSK_D, h=(CSK_D-3.2)/2+eps, $fn=40);
        }
        for (sy=[-1,1]) translate([CL_X+sy*(CL_BW/2+20), 0, CL_T/2]) cube([40, 2*CL_PY-CL_PD-1, CL_T+2], center=true);
    }
    translate([CL_X-CL_BW/2, -CL_NOSE_Y, -CL_NOSE]) cube([CL_BW, 2*CL_NOSE_Y, CL_NOSE+eps]);   // C15 nose
}
module amp_local() {   // frame with the header edge at local +Y [V4.2]
    difference() {
        translate([-AMP[0]/2-1.6,-AMP[1]/2-1.6,0]) cube([AMP[0]+3.2, AMP[1]+3.2, 4]);
        translate([-AMP[0]/2,-AMP[1]/2,2]) cube([AMP[0],AMP[1],5]);
        translate([-AMP[0]/2+2,-AMP[1]/2+2,-1]) cube([AMP[0]-4,AMP[1]-4,5]);
        translate([-4, AMP[1]/2-1, 1.5]) cube([8, 4, 5]);      // jumper exit on the header edge
        translate([-5, -AMP[1]/2-3, 1.5]) cube([10, 4, 5]);    // speaker-wire exit on the terminal edge
    }
}
module amp_place() translate([AMP_POS[0], AMP_POS[1], 0]) rotate([0,0, AMP_HDR_ANG-90]) children();   // local +Y = header edge
module base() {
    difference() {
        union() {
            cylinder(r=R, h=BT);
            difference() {
                cylinder(r=RI-CLR, h=BT+2.5);
                cylinder(r=RI-CLR-1.8, h=BT+3);
                for (a=BOSS_ANG) rotate([0,0,a]) translate([BOSS_R,0,0]) cylinder(d=BOSS_D+7, h=20);
                translate([RI-8, BH_Y[0]-1, 0]) cube([12, BH_Y[1]-BH_Y[0]+2, 20]);
                translate([-30, SPK_Y-12, 0]) cube([60, 12, 20]);
            }
            esp_cradle();
            usb_bulkhead();
            amp_place() translate([0,0,BT-eps]) amp_local();
            btn_boss();   // C14
            translate([0, SPK_Y, 0]) difference() {
                intersection() {
                    translate([-25, 0, BT-eps]) cube([50, 1.5+SPK_RIM+0.4+2, SPK_Z+14-BT]);
                    translate([0,-SPK_Y,0]) cylinder(r=RI-CLR, h=H);
                }
                translate([0, 1.5, 0]) rotate([-90,0,0]) hull() {
                    translate([0,-SPK_Z,0]) cylinder(d=SPK_D, h=SPK_RIM+0.4);
                    translate([0,-SPK_Z-40,0]) cylinder(d=SPK_D, h=SPK_RIM+0.4);
                }
                translate([0,-1,0]) rotate([-90,0,0]) hull() {
                    translate([0,-SPK_Z,0]) cylinder(d=SPK_OPEN, h=20);
                    translate([0,-SPK_Z-40,0]) cylinder(d=SPK_OPEN, h=20);
                }
                translate([0,1.5+SPK_RIM,0]) rotate([-90,0,0]) hull() {
                    translate([0,-SPK_Z,0]) cylinder(d=SPK_REAR, h=20);
                    translate([0,-SPK_Z-40,0]) cylinder(d=SPK_REAR, h=20);
                }
            }
        }
        for (a=BOSS_ANG) rotate([0,0,a]) translate([BOSS_R,0,-eps]) {
            cylinder(d=3.4, h=BT+5, $fn=24);
            cylinder(d1=CSK_D, d2=3.2, h=(CSK_D-3.2)/2, $fn=40);
        }
        for (a=[45,135,225,315]) rotate([0,0,a]) translate([FOOT_R,0,-eps]) cylinder(d=FOOT_D, h=FOOT_T);
        for (sy=[-1,1]) translate([CL_X, sy*CL_PY, CL_ZB-INSERT_L]) { cylinder(d=INSERT_D, h=INSERT_L+1, $fn=40); translate([0,0,INSERT_L-0.5+eps]) cylinder(d1=INSERT_D, d2=INSERT_D+1, h=0.5, $fn=40); }
        usb_port_cut(USB_Y);
        usb2_base_cut();
        btn_cut();    // C14
        for (i=[0:6]) translate([ESP_END_X-48+i*6.5, -3.5, -1]) cube([2.5, 7, BT+2]);
        for (i=[-2:2]) translate([i*6-1.25, -38, -1]) cube([2.5, 12, BT+2]);
    }
}

// ===================== GHOSTS (fit check) =====================
module esp_dummy() {   // C15: UPSIDE DOWN - PCB ZP..ZP+ESP_T, module + USB-C + header plastic BELOW, solder stubs above
    color("darkgreen") translate([X0, -ESP_WID/2, ZP]) cube([ESP_LEN, ESP_WID, ESP_T]);
    color("seagreen") translate([X0-ANT_L, -ANT_W/2, ZP-MOD_PCB]) cube([ANT_L+MOD_L_ON, ANT_W, MOD_PCB]);
    color("silver") translate([X0+0.5, -ANT_W/2+0.7, ZP-MOD_TOTAL]) cube([MOD_L_ON-1, ANT_W-1.4, MOD_TOTAL-MOD_PCB]);
    color("silver") for (y=[USB_Y, USB2_Y]) translate([ESP_END_X+USB_PROTR-USB_RL, y-USB_W_REAL/2, ZP-USB_RH_REAL]) cube([USB_RL, USB_W_REAL, USB_RH_REAL]);
    for (sy=[-1,1]) {
        color("black") translate([HDR_X0, sy*ESP_PINS-1.27, ZP-HDR_PL]) cube([HDR_X1-HDR_X0, 2.54, HDR_PL]);
        color("gold") translate([HDR_X0, sy*ESP_PINS-0.32, ZP-PIN_DOWN]) cube([HDR_X1-HDR_X0, 0.64, PIN_DOWN]);
        color("gold") translate([HDR_X0, sy*ESP_PINS-0.32, ZP+ESP_T]) cube([HDR_X1-HDR_X0, 0.64, PIN_STUB_UP]);
    }
}
module dupont_env() { for (sy=[-1,1]) color("black") translate([HDR_X0, sy*ESP_PINS-1.3, ZP-HDR_PL-DUP_L]) cube([HDR_X1-HDR_X0, 2.6, DUP_L]); }
module wire_env()   { for (sy=[-1,1]) color("orange",0.4) translate([HDR_X0, sy*ESP_PINS-1.3, ZP-HDR_PL-DUP_L-WIRE_BEND+0.3]) cube([HDR_X1-HDR_X0, 2.6, WIRE_BEND-0.3]); }
module plug_dummy(y=USB_Y) {   // plug centred on the REAL connector
    color("silver") translate([ESP_END_X+USB_PROTR-6.2, y-8.25/2, USB_ZC_REAL-2.4/2]) cube([6.65, 8.25, 2.4]);
    color("dimgray") translate([max(ESP_END_X+USB_PROTR+0.45, BH_X0+SLOT_T+0.05), y-OM_W/2, USB_ZC-OM_H/2]) cube([25, OM_W, OM_H]);
}
module spk_dummy() { color("dimgray") translate([0, SPK_Y+1.5+0.2, SPK_Z-0.4]) rotate([-90,0,0]) {
    cylinder(d=40, h=3.0); translate([0,0,3-eps]) cylinder(d1=36, d2=24, h=11); translate([0,0,13]) cylinder(d=21, h=7); }
    for (sx=[-1,1]) translate([sx*3-1, SPK_Y+1.5+0.2+3.0, SPK_Z-0.4+20-2]) cube([2, 0.8, 3+2]); }   // C19 solder lugs at 12 o'clock [V4.2]
module mic_board(s) let(c=mic_c(s)) translate([c[0], c[1], ZTI-SEAT_H-MIC_T]) {
    cylinder(d=MIC_RIB_D-0.02, h=MIC_T);
    rotate([0,0,mic_ang(s)]) translate([MIC_HDR_R-1.27, -3*2.54/2, -HDR_PL]) cube([2.54, 3*2.54, HDR_PL]);
    rotate([0,0,mic_ang(s)]) translate([MIC_HDR_R-1.3, -3*2.54/2-0.2, -MIC_FREE]) cube([2.6, 3*2.54+0.4, MIC_FREE-HDR_PL]);
}
module mic_dummy() { for (s=[-1,1]) color("royalblue") mic_board(s); }
module amp_dummy() amp_place() {
    color("purple") translate([-AMP_PCB[0]/2, -AMP_PCB[1]/2, BT+2]) cube([AMP_PCB[0], AMP_PCB[1], 1.6]);
    hy = AMP_PCB[1]/2 - AMP_HDR_IN;
    color("black") translate([-AMP_HDR_N*2.54/2, hy-1.27, BT+3.6]) cube([AMP_HDR_N*2.54, 2.54, HDR_PL]);
    color("black") translate([-AMP_HDR_N*2.54/2, hy-1.3, BT+3.6+HDR_PL]) cube([AMP_HDR_N*2.54, 2.6, DUP_L+8]);
    color("green") translate([-4, -AMP_PCB[1]/2+0.5, BT+3.6]) cube([8, 6, 7]);
}
module dummies() { esp_dummy(); dupont_env(); spk_dummy(); mic_dummy(); amp_dummy(); }

// ===================== ASSEMBLY =====================
module assembled(ex=0) {
    color("#3A3D40")    base();
    color("#3A3D40")    translate([0,0,1.6*ex]) body();
    color("#3A3D40")    translate([0,0,CAP_Z+3.3*ex]) cap();
    color("white")      translate([0,0,ZCB+2.6*ex]) carrier();
    color("lightcyan",0.8) translate([0,0,ZTI-LIP_T+3.3*ex]) diffuser();
    color("orange")     translate([0,0,CL_ZB+1.0*ex]) clamp();
}
module hard_parts() { base(); body(); translate([0,0,ZCB]) carrier(); translate([0,0,ZTI-LIP_T]) diffuser(); translate([0,0,CL_ZB]) clamp(); translate([0,0,CAP_Z]) cap(); }

if (part=="all")      assembled(0);
if (part=="all_parts") { assembled(0); dummies(); btn_dummy(); }
// print-oriented
if (part=="body")     translate([0,0,H]) rotate([180,0,0]) body();
if (part=="base")     base();
if (part=="carrier")  carrier();
if (part=="diffuser") diffuser();
if (part=="cap")      translate([0,0,TT]) rotate([180,0,0]) cap();
if (part=="clamp")    translate([0,0,CL_T]) rotate([180,0,0]) clamp();   // C15: flat top on the bed, nose up
// assembled coords (renders)
if (part=="r_body")     body();
if (part=="r_base")     base();
if (part=="r_carrier")  translate([0,0,ZCB]) carrier();
if (part=="r_diffuser") translate([0,0,ZTI-LIP_T]) diffuser();
if (part=="r_clamp")    translate([0,0,CL_ZB]) clamp();
if (part=="r_cap")      translate([0,0,CAP_Z]) cap();
if (part=="r_led")      translate([0,0,ZCB+C_FLOOR]) linear_extrude(0.6) offset(delta=-1.5) W2d();
if (part=="r_esp")      esp_dummy();
if (part=="r_amp")      amp_dummy();
if (part=="r_btn")      btn_dummy();
// collision tests: each must render EMPTY (or face contact only)
if (part=="hit_dummies") intersection() { hard_parts(); dummies(); }
if (part=="hit_wires")   intersection() { hard_parts(); wire_env(); }
if (part=="hit_plug")    intersection() { hard_parts(); plug_dummy(USB_Y); }
if (part=="hit_plug2")   intersection() { union() { base(); translate([0,0,CL_ZB]) clamp(); } plug_dummy(USB2_Y); }
if (part=="hit_btn")     intersection() { hard_parts(); btn_keepout(); }
if (part=="hit_btn_ghosts") intersection() { btn_keepout(); union() { dummies(); wire_env(); } }
if (part=="hit_btn_table") intersection() { btn_dummy(); table_env(); }
if (part=="hit_btn_body") intersection() { btn_dummy(); union() { body(); base(); } }
if (part=="hit_body_base") intersection() { body(); base(); }
if (part=="hit_clamp")   intersection() { translate([0,0,CL_ZB]) clamp(); union() { body(); translate([0,0,ZCB]) carrier(); esp_dummy(); } }
if (part=="hit_top")     { intersection() { body(); translate([0,0,ZCB]) carrier(); }
                           intersection() { body(); translate([0,0,ZTI-LIP_T]) diffuser(); }
                           intersection() { base(); translate([0,0,ZCB]) carrier(); } }
SLIDE_DZ = 0.5;
if (part=="hit_slide")   intersection() { translate([0,0,SLIDE_DZ]) body(); union() { base(); spk_dummy(); } }
// alignment probe: real connector box (grown 0.05) vs the COM frame cut and the body recess
if (part=="probe_usb")   intersection() { translate([ESP_END_X-1, USB_Y-USB_W_REAL/2, ZP-USB_RH_REAL]) cube([10, USB_W_REAL, USB_RH_REAL]); union() { base(); body(); } }
// sections
if (part=="sec_board")   intersection() { union() { color("gold") base(); color("orange") translate([0,0,CL_ZB]) clamp(); esp_dummy(); dupont_env(); color("silver") plug_dummy(); color("khaki") body(); }
                           translate([-70, USB_Y, -1]) cube([140, 70, 80]); }
if (part=="sec_btn")     intersection() { union() { color("gold") base(); color("red") btn_dummy(); } translate([-70, BTN_POS[1], -1]) cube([140, 70, 80]); }
if (part=="sec_amp")     intersection() { union() { color("gold") base(); amp_dummy(); esp_dummy(); }
                           translate([-70, AMP_POS[1], -1]) cube([140, 70, 80]); }
if (part=="info") echo(ZP=ZP, PCB_TOP=ZP+ESP_T, USB_ZC=USB_ZC, USB_ZC_REAL=USB_ZC_REAL, X0=X0, ESP_LEN=ESP_LEN,
    STOP_FACE=X0-STOP_GAP, STOP_BACK=X0-STOP_GAP-STOP_T, CL_X=CL_X, CL_ZB=CL_ZB, BH_ZT=BH_ZT,
    FREE_ABOVE_TO_CARRIER=ZCB-(ZP+ESP_T), USB2_Y=USB2_Y, BTN_POS=BTN_POS, BTN_ZP0=BTN_ZP0, BTN_ZP1=BTN_ZP1, BTN_TOP=BTN_TOP, BTN_KEEP_TOP=BTN_TOP+BTN_WIRE_L, ZCB=ZCB, MIC1=mic_c(1), MIC2=mic_c(-1),
    FRAME_Z=[USB_ZC-USB_RH/2-USB_TOL, USB_ZC+USB_RH/2+USB_TOL], CONN_Z=[ZP-USB_RH_REAL, ZP], RAIL_TOP=RAIL_TOP, TIE_TOP=TIE_TOP, ANT_BOTTOM=ZP-MOD_PCB, CL_NOSE=CL_NOSE, STOP_TOP=STOP_TOP,
    RECESS_Z=[USB_ZC-OH/2, USB_ZC+OH/2]);
// ghost exports for the section plots
if (part=="g_dupont") dupont_env();
if (part=="g_wires")  wire_env();
if (part=="g_plug")   plug_dummy(USB_Y);
if (part=="g_spk")    spk_dummy();
if (part=="g_mic")    mic_dummy();
if (part=="g_btnkeep") btn_keepout();
module tab_keep() for (t=C_TABS) translate([t[0],t[1],ZCB+C_FLOOR+0.01]) cylinder(d=TAB_POST_D+2*CLR, h=ZTI-ZCB-C_FLOOR-0.02, $fn=48);
// C16: post + CLR 0.3 against the carrier walls, diffuser, LED, mics + frames, speaker, wires, body wall
if (part=="hit_tabs") intersection() { tab_keep(); union() {
    translate([0,0,ZCB]) carrier(); translate([0,0,ZTI-LIP_T]) diffuser(); translate([0,0,CAP_Z]) cap();
    for (s=[-1,1]) mic_frame(s); mic_dummy(); spk_dummy(); wire_env(); dupont_env(); amp_dummy();
    difference() { cylinder(r=R+1, h=H); translate([0,0,-1]) cylinder(r=RI, h=H+2); } } }
// C21 wire envelopes (J1 on +Y, amp at (28,+28) header RIGHT / terminal LEFT, speaker at -Y)
J1Y = J1_SIDE*ESP_PINS;
WZ0 = ZP-HDR_PL-DUP_L;                                   // 20.3 bottom of the J1 Dupont housings
module j1_amp_env()  color("orange",0.4) translate([33, 11.4, WZ0]) cube([15, 9.6, (BT+3.6+HDR_PL+DUP_L+8)-WZ0]);   // J1 16-22 -> amp header (x ~36)
module spk_wire_env() color("green",0.4) {               // borne (left edge, x~19) -> riser -> over the board -> speaker terminals (up)
    translate([15.5, 24, 8])    cube([3.3, 8, 48.5-8]);  // riser between the clamp post (x<=15.2) and the borne
    translate([16, -42, 41])    cube([6, 74, 7.5]);      // over the board: above the solder stubs (39.8), under the carrier (52.4)
    translate([0, -45.4, 44.8]) cube([22, 5.4, 3.7]);    // down onto the terminals (x +/-3), in front of the keepers (y<=-46.3)
}
module mic_bundle_env() color("blue",0.3) {              // J1 3V3 + GPIO4-7 -> up at the +Y board edge -> fan to the mics under the carrier
    translate([-1.5, 14.8, WZ0]) cube([6, 2, 50-WZ0]);
    translate([-30, 16.8, 49]) cube([60, 13.2, 3]);
}
module btn_wire_env() color("purple",0.3) {              // GPIO9 -> over the amp area -> behind the riser -> down to the bottom button
    translate([19, 15, 16])  cube([14, 20, 9]);
    translate([-26, 32.5, 16]) cube([45, 2.5, 9]);
    translate([-34, 0, 16])  cube([10, 35, 14]);
}
module wire_envs() { j1_amp_env(); spk_wire_env(); mic_bundle_env(); btn_wire_env(); }
if (part=="g_ampwire") wire_envs();
if (part=="hit_ampwire") intersection() { hard_parts(); wire_envs(); }
if (part=="hit_ampwire_dummy") intersection() { union() { esp_dummy(); spk_dummy(); mic_dummy(); amp_dummy(); } wire_envs(); }
// speaker wire must not share space with the mic bundle, the mute wire, the jumpers or the keepers
if (part=="hit_spkwire") intersection() { spk_wire_env(); union() { mic_bundle_env(); btn_wire_env(); j1_amp_env(); spk_keepers(); } }
// C17 cap post vs carrier / diffuser / body (face contact on the carrier floor expected)
if (part=="hit_cap") intersection() { translate([0,0,CAP_Z]) cap(); union() { translate([0,0,ZCB]) carrier(); translate([0,0,ZTI-LIP_T]) diffuser(); body(); } }
// C19 keepers + 0.3 vs speaker, carrier, LED posts' neighbours, mics, wires
if (part=="hit_keep") intersection() { minkowski() { spk_keepers(); cube(2*CLR, center=true); }
    union() { spk_dummy(); translate([0,0,ZCB]) carrier(); translate([0,0,ZTI-LIP_T]) diffuser(); base(); mic_dummy(); wire_env(); amp_dummy(); } }
if (part=="hit_mics")   intersection() { union() { body(); translate([0,0,ZCB]) carrier(); translate([0,0,CAP_Z]) cap(); } mic_dummy(); }
// EVA feet ghost: 10 x 3 mm in the 1 mm recesses -> base 2 mm above the table
module feet_dummy() for (a=[45,135,225,315]) rotate([0,0,a]) translate([FOOT_R,0,FOOT_T-3]) cylinder(d=10, h=3);
if (part=="g_feet") feet_dummy();
if (part=="hit_btn_feet") intersection() { btn_keepout(); feet_dummy(); }

if (part=="g_fence_old") fence_old();
if (part=="g_fence_new") intersection() { base(); translate([0,0,BT]) union() { for (sy=[-1,1]) mirror([0, sy>0?0:1, 0]) { translate([ESP_END_X-3.4-FEN_FIL-0.01, 14.5, 0]) cube([3.4+FEN_FIL+1.4, 3.7+FEN_FIL, 40]); translate([X0-STOP_GAP-STOP_T-0.01, 14.5, 0]) cube([STOP_T+STOP_GAP+3+FEN_FIL+0.02, 3.7+FEN_FIL, 40]); } } }
if (part=="hit_fence") intersection() { fence_reinf(X0-STOP_GAP-STOP_T); union() { dummies(); wire_envs(); btn_keepout(); body(); translate([0,0,ZCB]) carrier(); translate([0,0,CL_ZB]) clamp(); plug_dummy(USB_Y); plug_dummy(USB2_Y); } }
if (part=="hit_fence_slide") intersection() { fence_reinf(X0-STOP_GAP-STOP_T); translate([0,0,SLIDE_DZ]) body(); }

// ---------- v1.7-touch2 validation ----------
if (part=="touch_outer") touch_outer();
if (part=="touch_inner") touch_inner();
if (part=="cap_cuts") cap_touch_cuts();
module feature_solids() {
    for (s=[-1,1]) mic_frame(s);
    spk_keepers();
    for (a=BOSS_ANG) rotate([0,0,a]) intersection() {
        translate([0,0,BT]) cylinder(r=R-1, h=ZTI-BT);
        hull() { translate([BOSS_R,0,BT]) cylinder(d=BOSS_D, h=ZTI-BT); translate([RI+1,0,BT]) cylinder(d=BOSS_D+2, h=ZTI-BT); }
    }
    for (t=C_TABS) translate([t[0],t[1],ZCB+C_FLOOR]) cylinder(d=TAB_POST_D, h=ZTI-ZCB-C_FLOOR+eps, $fn=48);
    translate([0,0,ZCB]) carrier();
    translate([0,0,ZTI-LIP_T]) diffuser();
    translate([0,0,CAP_Z]) cap();
}
if (part=="feature_solids") feature_solids();
// slider pockets vs internal features of the body / carrier / diffuser / cap (must be EMPTY)
if (part=="hit_touch_inner_features") intersection() { touch_inner(); feature_solids(); }
if (part=="hit_touch_inner_ghosts") intersection() { touch_inner(); union() { dummies(); wire_envs(); spk_dummy(); } }
if (part=="hit_touch_outer_cuts") intersection() { touch_outer(); union() { grille(); side_text(); usb_port_cut(USB_Y); translate([0,0,ZTI-1]) cylinder(r=RC+WIN/2+1.5, h=TT+2, $fn=192);
    for (s=[-1,1]) let(c=mic_c(s)) translate([c[0], c[1], ZTI-10]) cylinder(r=MIC_POCKET/2+1.6+0.5, h=20); } }
// ---- GPIO14 wire to the centre pad: board J1-20 (x ~45.2, +Y row) -> up the +Y board edge -> under the carrier floor -> carrier hole -> cap pad
module mic_wire_env() color("red",0.5) {
    translate([45.0, 14.6, WZ0]) cube([3.0, 3.0, 51.6-WZ0]);                       // A: vertical, +Y of the board edge, between the front fence (x>=48.6) and the amp jumpers
    hull() { translate([45.0, 14.6, 49.8]) cube([3.0, 3.0, 1.8]); translate([-1.5, MIC_WIRE_Y-1.5, 49.8]) cube([3.0, 3.0, 1.8]); }   // B: under the carrier floor (52.4), above the spk wire (48.5)
    translate([0, MIC_WIRE_Y, 49.8]) cylinder(d=3, h=CAP_Z-49.8, $fn=24);          // C: up through the carrier hole to the cap underside
}
if (part=="g_micwire") mic_wire_env();
// must be EMPTY (A is allowed to share the J1->amp jumper zone: it is the same bundle region, z<31)
if (part=="hit_micwire_hard") intersection() { mic_wire_env(); hard_parts(); }
if (part=="hit_micwire_ghosts") intersection() { mic_wire_env(); union() { esp_dummy(); spk_dummy(); mic_dummy(); amp_dummy(); dupont_env(); spk_wire_env(); mic_bundle_env(); btn_wire_env(); btn_keepout(); spk_keepers(); } }
if (part=="hit_micwire_ampenv") intersection() { mic_wire_env(); j1_amp_env(); }
// cap pocket must not touch the post's screw hole nor the post: pocket vs the cap's own screw hole + post core
module cap_core() { translate([0,0,-(CAP_Z-ZCB-C_FLOOR)]) cylinder(d=CAP_POST_D, h=CAP_Z-ZCB-C_FLOOR+TT, $fn=48); }
if (part=="hit_cap_pocket_post") intersection() { translate([0,0,-eps]) difference() { cylinder(r=MIC_PAD_R, h=T_PK_TOP+eps, $fn=96); translate([0,0,-1]) cylinder(r=MIC_PAD_R0, h=T_PK_TOP+3, $fn=96); } cap_core(); }
// render helper: black paint inlay (slider icons on the body, glyph on the cap) in assembled coordinates
if (part=="render_inlay") union() {
    intersection() {
        union() {
            wall_art(-20.5, B_ZC, R-T_GROOVE-T_ICON) icon_minus();
            wall_art( 20.5, B_ZC, R-T_GROOVE-T_ICON) icon_plus();
            rotate([0,0,ang_u(-9.3)]) rotate_extrude(angle=ang_u(9.3)-ang_u(-9.3), $fn=360) translate([R-T_GROOVE-T_ICON, B_ZC-0.6]) square([T_ICON+T_GROOVE+1, 1.2]);
            wall_art( 10.9, B_ZC, R-T_GROOVE-T_ICON) arrow_head( 1);
            wall_art(-10.9, B_ZC, R-T_GROOVE-T_ICON) arrow_head(-1);
        }
        cylinder(r=R-T_GROOVE, h=H, $fn=360);
    }
    translate([0,0,H-T_DISH-T_ICON]) linear_extrude(T_ICON) rotate([0,0,MIC_GLYPH_ROT]) mic_glyph();
}
