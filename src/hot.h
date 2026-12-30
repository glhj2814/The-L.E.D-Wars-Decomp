/* For the functions of the original that are called most (HOT in tools/recomp/recomp.py): registers, flags and the address of the memory are local variables here, which the compiler keeps in real registers.
   What is called gets them back in the Cpu before, and they are read again after (KEEP, BACK). The results are the same. Included after cpu.h and only by hot.c. */
#ifndef HOT_H
#define HOT_H
#undef EAX
#undef ECX
#undef EDX
#undef EBX
#undef ESP
#undef EBP
#undef ESI
#undef EDI
#undef AX
#undef CX
#undef DX
#undef BX
#undef SP
#undef BP
#undef SI
#undef DI
#undef AL
#undef CL
#undef DL
#undef BL
#undef AH
#undef CH
#undef DH
#undef BH
#undef FCF
#undef FZF
#undef FSF
#undef FOF
#undef FPF
#undef MEM
#define EAX ax_.d
#define ECX cx_.d
#define EDX dx_.d
#define EBX bx_.d
#define ESP sp_
#define EBP bp_.d
#define ESI si_.d
#define EDI di_.d
#define AX ax_.w
#define CX cx_.w
#define DX dx_.w
#define BX bx_.w
#define BP bp_.w
#define SI si_.w
#define DI di_.w
#define AL ax_.b.l
#define CL cx_.b.l
#define DL dx_.b.l
#define BL bx_.b.l
#define AH ax_.b.h
#define CH cx_.b.h
#define DH dx_.b.h
#define BH bx_.b.h
#define FCF cf_
#define FZF zf_
#define FSF sf_
#define FOF of_
#define FPF pf_
#define MEM(a) (mem_ + (u32)(a))
#define HOT Reg ax_ = c->r[0], cx_ = c->r[1], dx_ = c->r[2], bx_ = c->r[3], bp_ = c->r[5], si_ = c->r[6], di_ = c->r[7]; u32 sp_ = c->r[4].d, cf_ = c->cf, zf_ = c->zf, sf_ = c->sf, of_ = c->of, pf_ = c->pf; u8 *const mem_ = g_mem;
#define KEEP { c->r[0] = ax_; c->r[1] = cx_; c->r[2] = dx_; c->r[3] = bx_; c->r[4].d = sp_; c->r[5] = bp_; c->r[6] = si_; c->r[7] = di_; c->cf = cf_; c->zf = zf_; c->sf = sf_; c->of = of_; c->pf = pf_; }
#define BACK { ax_ = c->r[0]; cx_ = c->r[1]; dx_ = c->r[2]; bx_ = c->r[3]; sp_ = c->r[4].d; bp_ = c->r[5]; si_ = c->r[6]; di_ = c->r[7]; cf_ = c->cf; zf_ = c->zf; sf_ = c->sf; of_ = c->of; pf_ = c->pf; }
/* idiv; what divides by nothing or does not fit goes the long way and is reported there */
#define IDIV(v, at) { s32 d_ = (s32)(v), n_ = (s32)EAX; if (d_ > 0 && (s32)EDX == n_ >> 31) { EAX = (u32)(n_ / d_); EDX = (u32)(n_ % d_); } else { KEEP idiv32(c, (u32)d_, at); BACK } }
/* f_0044457C, the C library's cut of the fraction, with the same traces below the stack */
#define CHOP(ret) { double v_ = ST(0); M32(ESP - 4u) = ret; M32(ESP - 8u) = EAX; M16(ESP - 8u) = c->fcw; M32(ESP - 12u) = M32(ESP - 8u); M8(ESP - 11u) = 0x1fu; c->eip = ret; ST(0) = v_ > -2147483000. && v_ < 2147483000. && (v_ >= 1 || v_ <= -1) ? (double)(s32)v_ : trunc(v_); }
#endif
