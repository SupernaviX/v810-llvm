#include "V810.h"
#include "V810MCAsmInfo.h"
#include "V810MCExpr.h"
#include "llvm/MC/MCExpr.h"

using namespace llvm;

static void printSpecifierExpr(const MCAsmInfo &MAI, raw_ostream &OS,
                               const MCSpecifierExpr &S) {
  bool parens = V810MCExpr::printSpecifier(OS, S.getSpecifier());

  if (parens) OS << '(';
  MAI.printExpr(OS, *S.getSubExpr());
  if (parens) OS << ')';
}

V810AsmInfo::V810AsmInfo(const Triple &TT,
                         const MCTargetOptions &Options)
    : MCAsmInfoELF(TT, Options) {
  CodePointerSize = 4;
  MinInstAlignment = 2;
  MaxInstLength = 4;
  IsLittleEndian = true;
  SupportsDebugInformation = true;
  UsesCFIWithoutEH = true;

  SpecifierExprPrintFn = printSpecifierExpr;
}
