#include "RelocScan.h"
#include "Symbols.h"
#include "SyntheticSections.h"
#include "Target.h"
#include "lld/Common/ErrorHandler.h"
#include "llvm/Support/Endian.h"

using namespace llvm;
using namespace llvm::support::endian;
using namespace llvm::ELF;
using namespace lld;
using namespace lld::elf;

namespace {
class V810 final : public TargetInfo {
public:
  V810(Ctx &);
  RelExpr getRelExpr(RelType type, const Symbol &s,
                     const uint8_t *loc) const override;
  void scanSectionImpl(InputSection &sec, ArrayRef<Elf_Rela> rels,
                       unsigned shard) override;
  void relocate(uint8_t *loc, const Relocation &rel,
                uint64_t val) const override;
};
} // namespace

V810::V810(Ctx &ctx) : TargetInfo(ctx) {
  symbolicRel = R_V810_16;
}

RelExpr V810::getRelExpr(RelType type, const Symbol &s,
                         const uint8_t *loc) const {
  switch (type) {
  case R_V810_NONE:
    return R_NONE;
  case R_V810_5:
  case R_V810_8:
  case R_V810_16:
  case R_V810_32:
  case R_V810_LO:
  case R_V810_HI:
  case R_V810_HI_S:
  case R_V810_ZDAOFF:
    return R_ABS;
  case R_V810_SDAOFF:
    return RE_V810_GP;
  case R_V810_DISP8:
  case R_V810_DISP16:
  case R_V810_DISP32:
  case R_V810_9_PCREL:
  case R_V810_26_PCREL:
    return R_PC;
  default:
    Err(ctx) << getErrorLoc(ctx, loc) << "unknown relocation (" << type.v
             << ") against symbol " << &s;
    return R_NONE;
  }
}

void V810::scanSectionImpl(InputSection &sec, ArrayRef<Elf_Rela> rels,
                           unsigned shard) {
  RelocScan rs(ctx, &sec, shard);
  sec.relocations.reserve(rels.size());
  for (auto it = rels.begin(); it != rels.end(); ++it) {
    const Elf_Rela &rel = *it;
    RelType type = rel.getType(false);
    uint32_t symIndex = rel.getSymbol(false);
    Symbol &sym = sec.file->getSymbol(symIndex);
    uint64_t offset = rel.r_offset;
    if (sym.isUndefined() && symIndex != 0 &&
        rs.maybeReportUndefined(cast<Undefined>(sym), offset))
      continue;
    int64_t addend = rel.r_addend;
    RelExpr expr;
    switch (type) {
    case R_V810_NONE:
      continue;

    case R_V810_5:
    case R_V810_8:
    case R_V810_16:
    case R_V810_32:
    case R_V810_HI:
    case R_V810_HI_S:
    case R_V810_LO:
    case R_V810_ZDAOFF:
      expr = R_ABS;
      break;

    case R_V810_SDAOFF:
      expr = RE_V810_GP;
      break;

    case R_V810_9_PCREL:
    case R_V810_26_PCREL:
    case R_V810_DISP8:
    case R_V810_DISP16:
    case R_V810_DISP32:
      rs.processR_PC(type, offset, addend, sym);
      continue;
    default:
      Err(ctx) << getErrorLoc(ctx, sec.content().data() + offset)
               << "unknown relocation (" << type.v << ") against symbol "
               << &sym;
      continue;
    }
    rs.process(expr, type, offset, sym, addend);
  }
}

// little-endian, but first and last halfwords are swapped
static uint32_t read32vb(const uint8_t *loc) {
  return static_cast<uint32_t>(read16le(loc) << 16)
      + static_cast<uint32_t>(read16le(loc + 2));
}
static void write32vb(uint8_t *loc, uint32_t val) {
  write16le(loc, static_cast<uint16_t>(val >> 16));
  write16le(loc + 2, static_cast<uint16_t>(val));
}

void V810::relocate(uint8_t *loc, const Relocation &rel,
                    uint64_t val) const {
  switch(rel.type) {
  case R_V810_32:
  case R_V810_DISP32:
    checkInt(ctx, loc, val, 32, rel);
    write32le(loc, val & 0xffffffff);
    break;
  case R_V810_16:
  case R_V810_DISP16:
    checkInt(ctx, loc, val, 16, rel);
    write16le(loc + 2, val & 0x0000ffff);
    break;
  case R_V810_8:
  case R_V810_DISP8:
    checkInt(ctx, loc, val, 8, rel);
    *(loc + 2) = val & 0x000000ff;
    break;
  case R_V810_5:
    checkInt(ctx, loc, val, 5, rel);
    *loc = val & 0x1f;
    break;
  case R_V810_LO:
    checkInt(ctx, loc, val, 32, rel);
    write16le(loc + 2, val & 0x0000ffff);
    break;
  case R_V810_HI:
    checkInt(ctx, loc, val, 32, rel);
    write16le(loc + 2, (val >> 16) & 0x0000ffff);
    break;
  case R_V810_HI_S:
    checkInt(ctx, loc, val, 32, rel);
    // add one to HI if LO would be negative
    write16le(loc + 2, ((val >> 16) & 0x0000ffff) + ((val & 0x8000) != 0));
    break;
  case R_V810_SDAOFF:
  case R_V810_ZDAOFF:
  case R_V810_TDAOFF:
    checkInt(ctx, loc, val, 16, rel);
    write16le(loc + 2, val);
    break;
  case R_V810_9_PCREL:
    checkInt(ctx, loc, val, 9, rel);
    write16le(loc, (read16le(loc) & ~0x01ff) | (val & 0x01ff));
    break;
  case R_V810_26_PCREL:
    checkInt(ctx, loc, val, 26, rel);
    write32vb(loc, (read32vb(loc) & ~0x03ffffff) | (val & 0x03ffffff));
    break;
  default:
    llvm_unreachable("unknown relocation");
  }
}

void elf::setV810TargetInfo(Ctx &ctx) { ctx.target.reset(new V810(ctx)); }
void elf::setV830TargetInfo(Ctx &ctx) { ctx.target.reset(new V810(ctx)); }
