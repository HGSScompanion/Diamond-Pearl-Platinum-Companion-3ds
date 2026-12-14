#define NSPEC 493
#define NMOVE 467
#define NABIL 123
#define NTM 92
#define NTMS 100
#define NFLV 1580
#define GAME_TITLE "Diamond, Pearl and Platinum"
#define DXAB 2
#define VBITS 3
#define VALL 7
#define NVER 3
#define VN1 "Diamond"
#define VN2 "Pearl"
#define VN3 "Platinum"
#define DXEXC1(u) (((u) & 1) && !((u) & 2))
#define DXEXC2(u) (((u) & 2) && !((u) & 1))
#include "regdex.h"
#include <errno.h>
static int dxToolsRet = 0, dxToolsBack = 0, dxHomeRet = 0;
static void themeApply(void);
#include "fieldnote.h"
