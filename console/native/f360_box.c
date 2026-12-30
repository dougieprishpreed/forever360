/* forever360 (hw70): see f360_box.h. Entered from the game's code by a jump: nothing here may need r2 or r13. */
#include "f360_box.h"
unsigned int g_f360_box_through_n, g_f360_box_planes_n;   /* calls, for the 10 s report (one thread's, in the main) */
__attribute__((noinline)) void f360_guest_box_through(float* out, const float* box, const float* m)
{
    g_f360_box_through_n++;
    f360_box_through(out, box, m);
}
__attribute__((noinline)) unsigned int f360_guest_box_planes(const float* planes, const float* box)
{
    g_f360_box_planes_n++;
    return f360_box_planes(planes, box);
}
