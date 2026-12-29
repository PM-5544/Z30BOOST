/* Stock EXPEED 6 IPU (service 0x0d, 0x100e9b08) hardware 5568x3712 NV16 ->
 * 720x480 NV12 direct LCD scanout preview. Zero CPU pixel conversion,
 * zero OpenVG scaling, zero mosaic. */
#ifndef C20_FRAME_H
#define C20_FRAME_H
enum { VW=720, VH=480, VP=VW*VH, VS=VP*4, STRIDE12=8400 };
struct View {
    U pixels, lock, published, on_screen, delivered, last_edge;
    U first, last, rendered, missed, expired, busy, cost_peak, age_peak;
    U first_ui, last_ui, calls, clears, context, timeout, context_miss;
    U draw_entry, draw_return, reject, limit;
    U desc[23];
    B tone[4096];
};
#endif
