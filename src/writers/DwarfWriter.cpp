#include "ptasm/writers/Dwarf.h"
#include "ptasm/assembler/SourceMap.h"
#include "ptasm/assembler/Bom.h"
#include "ptasm/cpu/Abi.h"
#include "ptasm/cpu/Machine.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <array>
#include <string>
#include <utility>
#include <vector>

namespace {

// The DWARF 5 constants used here (DWARF 5 standard, section 7).
constexpr std::uint8_t kTagCompileUnit = 0x11;
constexpr std::uint8_t kChildrenNo = 0x00;
constexpr std::uint8_t kAtName = 0x03;
constexpr std::uint8_t kAtStmtList = 0x10;
constexpr std::uint8_t kAtLowPc = 0x11;
constexpr std::uint8_t kAtHighPc = 0x12;
constexpr std::uint8_t kAtLanguage = 0x13;
constexpr std::uint8_t kAtCompDir = 0x1b;
constexpr std::uint8_t kAtProducer = 0x25;
constexpr std::uint8_t kAtRanges = 0x55;
constexpr std::uint8_t kFormAddr = 0x01;
constexpr std::uint8_t kFormData2 = 0x05;
constexpr std::uint8_t kFormString = 0x08;
constexpr std::uint8_t kFormUdata = 0x0f;
constexpr std::uint8_t kFormSecOffset = 0x17;
constexpr std::uint16_t kLangMipsAssembler = 0x8001; // what GNU as writes for assembly source
constexpr std::uint8_t kUnitCompile = 0x01;
constexpr std::uint16_t kVersion = 5;
constexpr std::uint16_t kArangesVersion = 2;
constexpr std::uint8_t kLnsCopy = 1;
constexpr std::uint8_t kLnsAdvancePc = 2;
constexpr std::uint8_t kLnsAdvanceLine = 3;
constexpr std::uint8_t kLnsSetFile = 4;
constexpr std::uint8_t kLneEndSequence = 1;
constexpr std::uint8_t kLneSetAddress = 2;
constexpr std::uint8_t kLnctPath = 1;
constexpr std::uint8_t kLnctDirectoryIndex = 2;
constexpr std::uint8_t kRleEndOfList = 0;
constexpr std::uint8_t kRleStartLength = 7;
// The line program's header: GNU as's values. Only the standard opcodes
// above are used, so line_base and line_range only need to be valid.
constexpr std::int8_t kLineBase = -5;
constexpr std::uint8_t kLineRange = 14;
constexpr std::uint8_t kOpcodeBase = 13;
constexpr std::array<std::uint8_t, kOpcodeBase - 1> kStandardOpcodeLengths{0, 1, 1, 1, 1, 0, 0, 0, 1, 0, 0, 1};
constexpr int kOffsetSize = 4; // 32-bit DWARF
constexpr unsigned kBitsPerByte = 8;
constexpr unsigned kLebBits = 7; // value bits in each LEB128 byte
constexpr unsigned kLow7 = 0x7f;
constexpr unsigned kMore = 0x80;
constexpr unsigned kSignBit = 0x40;
// Where .debug_rnglists' first list starts: after its header.
constexpr int64_t kRangeListsHeader = 12;

// The order buildDwarf returns the sections in.
constexpr size_t kAbbrev = 0;
constexpr size_t kInfo = 1;
constexpr size_t kLine = 2;
constexpr size_t kRangeLists = 4; // after .debug_aranges

// One debug section's bytes, in the CPU's byte order.
class Emitter {
public:
    Emitter(std::string name, ByteOrder order) : order(order) { section.name = std::move(name); }

    void u8(unsigned value) { section.bytes.push_back(static_cast<char>(value)); }
    void fixed(uint64_t value, int size) { // NOLINT(bugprone-easily-swappable-parameters) -- a value, then its width
        size_t const start = section.bytes.size();
        section.bytes.resize(start + static_cast<size_t>(size));
        for (int byte = 0; byte < size; ++byte) {
            auto const index = static_cast<size_t>(order == ByteOrder::little ? byte : size - 1 - byte);
            section.bytes[start + index] = static_cast<char>(value >> (kBitsPerByte * static_cast<unsigned>(byte)));
        }
    }
    void uleb(uint64_t value) {
        while (true) {
            unsigned const byte = value & kLow7;
            value >>= kLebBits;
            if (value == 0) {
                u8(byte);
                return;
            }
            u8(byte | kMore);
        }
    }
    void sleb(int64_t value) {
        bool more = true;
        while (more) {
            unsigned const byte = static_cast<uint64_t>(value) & kLow7;
            value >>= kLebBits; // arithmetic: keeps the sign
            bool const signBit = (byte & kSignBit) != 0;
            more = (value != 0 || signBit) && (value != -1 || !signBit);
            u8(more ? byte | kMore : byte);
        }
    }
    void string(const std::string& text) {
        section.bytes.insert(section.bytes.end(), text.begin(), text.end());
        u8(0);
    }
    // A field the object format relocates; it holds 0 here.
    void reference(int size, DebugReference::Target target, size_t index, int64_t addend) {
        section.references.push_back(
            {.offset = section.bytes.size(), .size = size, .target = target, .index = index, .addend = addend});
        fixed(0, size);
    }
    // The last reference is PC-relative (.eh_frame's pc_begin).
    void markPcRelative() { section.references.back().pcRelative = true; }
    // A 32-bit length to fill in with patchLength once its extent is known.
    size_t length() {
        size_t const position = section.bytes.size();
        fixed(0, kOffsetSize);
        return position;
    }
    // The length field at `position`: the bytes after it, up to here.
    void patchLength(size_t position) {
        uint64_t const value = section.bytes.size() - position - kOffsetSize;
        for (int byte = 0; byte < kOffsetSize; ++byte) {
            auto const index = static_cast<size_t>(order == ByteOrder::little ? byte : kOffsetSize - 1 - byte);
            section.bytes[position + index] = static_cast<char>(value >> (kBitsPerByte * static_cast<unsigned>(byte)));
        }
    }
    [[nodiscard]] size_t size() const { return section.bytes.size(); }
    DebugSection take() { return std::move(section); }

private:
    DebugSection section;
    ByteOrder order;
};

// A code section with instructions: its Bom index, its size, and its rows
// (section offset, source line).
struct CodeSection {
    size_t index{};
    int64_t size{};
    std::vector<std::pair<int64_t, size_t>> rows;
};

std::vector<CodeSection> codeSections(const Bom& bom) {
    std::vector<CodeSection> result;
    for (size_t index = 0; index < bom.sections.size(); ++index) {
        const Section& block = bom.sections[index];
        if (!isCodeSectionName(block.sectionName)) {
            continue;
        }
        CodeSection code{.index = index};
        for (const Statement& line : block.lines) {
            int64_t const offset = line.address - block.address;
            code.size = std::max(code.size, offset + static_cast<int64_t>(line.size));
            if (instructionOf(line) != nullptr && line.size > 0) {
                code.rows.emplace_back(offset, line.lineNumber);
            }
        }
        if (!code.rows.empty()) {
            result.push_back(std::move(code));
        }
    }
    return result;
}

DebugSection abbreviations(ByteOrder order, bool oneSection) {
    Emitter out(".debug_abbrev", order);
    out.uleb(1);
    out.uleb(kTagCompileUnit);
    out.u8(kChildrenNo);
    for (auto const& [attribute, form] : {std::pair{kAtName, kFormString}, {kAtCompDir, kFormString},
                                         {kAtProducer, kFormString}, {kAtLanguage, kFormData2},
                                         {kAtStmtList, kFormSecOffset}, {kAtLowPc, kFormAddr}}) {
        out.uleb(attribute);
        out.uleb(form);
    }
    out.uleb(oneSection ? kAtHighPc : kAtRanges);
    out.uleb(oneSection ? kFormUdata : kFormSecOffset);
    out.u8(0);
    out.u8(0);
    out.u8(0); // the end of the table
    return out.take();
}

DebugSection compileUnit(const std::vector<CodeSection>& code, const DebugSource& source, ByteOrder order,
                         int addressSize) {
    Emitter out(".debug_info", order);
    size_t const length = out.length();
    out.fixed(kVersion, 2);
    out.u8(kUnitCompile);
    out.u8(static_cast<unsigned>(addressSize));
    out.reference(kOffsetSize, DebugReference::Target::debug, kAbbrev, 0);
    out.uleb(1);
    out.string(source.name);
    out.string(source.directory);
    out.string(source.producer);
    out.fixed(kLangMipsAssembler, 2);
    out.reference(kOffsetSize, DebugReference::Target::debug, kLine, 0);
    if (code.size() == 1) {
        out.reference(addressSize, DebugReference::Target::code, code.front().index, 0);
        out.uleb(static_cast<uint64_t>(code.front().size));
    } else {
        out.fixed(0, addressSize); // the base address for the range list's start_length entries
        out.reference(kOffsetSize, DebugReference::Target::debug, kRangeLists, kRangeListsHeader);
    }
    out.patchLength(length);
    return out.take();
}

DebugSection lineTable(const std::vector<CodeSection>& code, const DebugSource& source, ByteOrder order,
                       int addressSize) {
    Emitter out(".debug_line", order);
    size_t const length = out.length();
    out.fixed(kVersion, 2);
    out.u8(static_cast<unsigned>(addressSize));
    out.u8(0); // segment_selector_size
    size_t const headerLength = out.length();
    out.u8(1); // minimum_instruction_length
    out.u8(1); // maximum_operations_per_instruction
    out.u8(1); // default_is_stmt
    out.u8(static_cast<std::uint8_t>(kLineBase));
    out.u8(kLineRange);
    out.u8(kOpcodeBase);
    for (std::uint8_t const operands : kStandardOpcodeLengths) {
        out.u8(operands);
    }
    out.u8(1); // directory entry format: a path
    out.uleb(kLnctPath);
    out.uleb(kFormString);
    out.uleb(1);
    out.string(source.directory);
    out.u8(2); // file entry format: a path and its directory
    out.uleb(kLnctPath);
    out.uleb(kFormString);
    out.uleb(kLnctDirectoryIndex);
    out.uleb(kFormUdata);
    // File 0 is the compile unit's own file; the program's file register
    // starts at 1, so it is listed again there, as GNU as does. Then each
    // included file (plan 0.2:E2.A7), as SourceMap numbers them from 1.
    size_t const included = source.sourceMap && !source.sourceMap->files.empty() ? source.sourceMap->files.size() - 1 : 0;
    out.uleb(2 + included);
    for (int file = 0; file < 2; ++file) {
        out.string(source.name);
        out.uleb(0);
    }
    for (size_t file = 1; file <= included; ++file) {
        out.string(source.sourceMap->files[file]);
        out.uleb(0);
    }
    out.patchLength(headerLength);

    for (const CodeSection& section : code) {
        int64_t address = section.rows.front().first;
        size_t line = 1;
        out.u8(0); // an extended opcode: its length, then the opcode
        out.uleb(1 + static_cast<uint64_t>(addressSize));
        out.u8(kLneSetAddress);
        out.reference(addressSize, DebugReference::Target::code, section.index, address);
        size_t file = 1;
        for (auto const& [offset, assembledLine] : section.rows) {
            SourceMap::Origin const origin =
                source.sourceMap ? originOf(*source.sourceMap, assembledLine) : SourceMap::Origin{.file = 0, .line = assembledLine};
            size_t const sourceLine = origin.line;
            if (size_t const lineFile = origin.file + 1; lineFile != file) {
                out.u8(kLnsSetFile);
                out.uleb(lineFile);
                file = lineFile;
            }
            if (sourceLine != line) {
                out.u8(kLnsAdvanceLine);
                out.sleb(static_cast<int64_t>(sourceLine) - static_cast<int64_t>(line));
                line = sourceLine;
            }
            if (offset != address) {
                out.u8(kLnsAdvancePc);
                out.uleb(static_cast<uint64_t>(offset - address));
                address = offset;
            }
            out.u8(kLnsCopy);
        }
        if (section.size != address) {
            out.u8(kLnsAdvancePc);
            out.uleb(static_cast<uint64_t>(section.size - address));
        }
        out.u8(0);
        out.uleb(1);
        out.u8(kLneEndSequence);
    }
    out.patchLength(length);
    return out.take();
}

DebugSection addressRanges(const std::vector<CodeSection>& code, ByteOrder order, int addressSize) {
    Emitter out(".debug_aranges", order);
    size_t const length = out.length();
    out.fixed(kArangesVersion, 2);
    out.reference(kOffsetSize, DebugReference::Target::debug, kInfo, 0);
    out.u8(static_cast<unsigned>(addressSize));
    out.u8(0); // segment_selector_size
    while (out.size() % static_cast<size_t>(2 * addressSize) != 0) {
        out.u8(0); // the tuples start at a multiple of their own size
    }
    for (const CodeSection& section : code) {
        out.reference(addressSize, DebugReference::Target::code, section.index, 0);
        out.fixed(static_cast<uint64_t>(section.size), addressSize);
    }
    out.fixed(0, addressSize);
    out.fixed(0, addressSize);
    out.patchLength(length);
    return out.take();
}

DebugSection rangeLists(const std::vector<CodeSection>& code, ByteOrder order, int addressSize) {
    Emitter out(".debug_rnglists", order);
    size_t const length = out.length();
    out.fixed(kVersion, 2);
    out.u8(static_cast<unsigned>(addressSize));
    out.u8(0); // segment_selector_size
    out.fixed(0, kOffsetSize); // offset_entry_count: the list is found by DW_AT_ranges' offset
    for (const CodeSection& section : code) {
        out.u8(kRleStartLength);
        out.reference(addressSize, DebugReference::Target::code, section.index, 0);
        out.uleb(static_cast<uint64_t>(section.size));
    }
    out.u8(kRleEndOfList);
    out.patchLength(length);
    return out.take();
}

} // namespace

int dwarfAddressSize(int addressBits) {
    constexpr int kSmallest = 2;
    int bytes = kSmallest;
    while (bytes * static_cast<int>(kBitsPerByte) < addressBits) {
        bytes *= 2;
    }
    return bytes;
}

std::vector<DebugSection> buildDwarf(const Bom& bom, const DebugSource& source) {
    std::vector<CodeSection> const code = codeSections(bom);
    if (code.empty()) {
        return {};
    }
    ByteOrder const order = bom.machine.description.byteOrder;
    int const addressSize = dwarfAddressSize(bom.machine.description.addressBits);
    std::vector<DebugSection> sections;
    sections.push_back(abbreviations(order, code.size() == 1));
    sections.push_back(compileUnit(code, source, order, addressSize));
    sections.push_back(lineTable(code, source, order, addressSize));
    sections.push_back(addressRanges(code, order, addressSize));
    if (code.size() > 1) {
        sections.push_back(rangeLists(code, order, addressSize));
    }
    return sections;
}

namespace {

// The call frame instructions used here (DWARF 5 standard, section 7.24).
constexpr std::uint8_t kCfaAdvanceLoc = 0x40;
constexpr std::uint8_t kCfaOffset = 0x80;
constexpr std::uint8_t kCfaRestore = 0xc0;
constexpr std::uint8_t kCfaNop = 0x00;
constexpr std::uint8_t kCfaAdvanceLoc1 = 0x02;
constexpr std::uint8_t kCfaAdvanceLoc2 = 0x03;
constexpr std::uint8_t kCfaAdvanceLoc4 = 0x04;
constexpr std::uint8_t kCfaOffsetExtended = 0x05;
constexpr std::uint8_t kCfaRestoreExtended = 0x06;
constexpr std::uint8_t kCfaRememberState = 0x0a;
constexpr std::uint8_t kCfaRestoreState = 0x0b;
constexpr std::uint8_t kCfaDefCfa = 0x0c;
constexpr std::uint8_t kCfaDefCfaRegister = 0x0d;
constexpr std::uint8_t kCfaDefCfaOffset = 0x0e;
constexpr std::uint8_t kCfaOffsetExtendedSf = 0x11;
constexpr unsigned kLowSixBits = 0x3f;   // a register or delta in the opcode byte
constexpr int kInlineRegisters = 64;      // registers DW_CFA_offset/restore hold inline
constexpr std::uint8_t kEhPcrelSdata4 = 0x1b; // DW_EH_PE_pcrel | DW_EH_PE_sdata4
constexpr uint64_t kDebugCieId = 0xffffffff;
constexpr std::uint8_t kEhVersion = 1;
constexpr std::uint8_t kDebugFrameVersion = 4;
constexpr int kOneByte = 0xff;
constexpr int kTwoBytes = 0xffff;

struct FrameFormat {
	bool eh = true;            // .eh_frame, else .debug_frame
	int addressSize{};
	ptasm::UnwindRules rules;
};

// DW_CFA_offset: `offset` bytes from the CFA, factored by the data alignment.
void savedAt(Emitter& out, int reg, int64_t offset, const FrameFormat& format) { // NOLINT(bugprone-easily-swappable-parameters) -- a register, then its offset
	int64_t const factored = offset / format.rules.dataAlign;
	if (factored < 0) {
		out.u8(kCfaOffsetExtendedSf);
		out.uleb(static_cast<uint64_t>(reg));
		out.sleb(factored);
	} else if (reg < kInlineRegisters) {
		out.u8(kCfaOffset | static_cast<unsigned>(reg));
		out.uleb(static_cast<uint64_t>(factored));
	} else {
		out.u8(kCfaOffsetExtended);
		out.uleb(static_cast<uint64_t>(reg));
		out.uleb(static_cast<uint64_t>(factored));
	}
}

void advance(Emitter& out, uint64_t delta) {
	if (delta <= kLowSixBits) {
		out.u8(kCfaAdvanceLoc | static_cast<unsigned>(delta));
	} else if (delta <= kOneByte) {
		out.u8(kCfaAdvanceLoc1);
		out.fixed(delta, 1);
	} else if (delta <= kTwoBytes) {
		out.u8(kCfaAdvanceLoc2);
		out.fixed(delta, 2);
	} else {
		out.u8(kCfaAdvanceLoc4);
		out.fixed(delta, 4);
	}
}

void rule(Emitter& out, const FrameRule& frameRule, const FrameFormat& format) {
	using Op = FrameRule::Op;
	auto const reg = static_cast<uint64_t>(frameRule.reg);
	switch (frameRule.op) {
		case Op::defCfa:
			out.u8(kCfaDefCfa);
			out.uleb(reg);
			out.uleb(static_cast<uint64_t>(frameRule.value));
			return;
		case Op::defCfaOffset:
			out.u8(kCfaDefCfaOffset);
			out.uleb(static_cast<uint64_t>(frameRule.value));
			return;
		case Op::defCfaRegister:
			out.u8(kCfaDefCfaRegister);
			out.uleb(reg);
			return;
		case Op::offset:
			savedAt(out, frameRule.reg, frameRule.value, format);
			return;
		case Op::restore:
			if (frameRule.reg < kInlineRegisters) {
				out.u8(kCfaRestore | static_cast<unsigned>(frameRule.reg));
			} else {
				out.u8(kCfaRestoreExtended);
				out.uleb(reg);
			}
			return;
		case Op::rememberState:
			out.u8(kCfaRememberState);
			return;
		case Op::restoreState:
			out.u8(kCfaRestoreState);
			return;
	}
}

// Each entry is padded with DW_CFA_nop, as llvm-mc pads it: to 4 bytes
// in .eh_frame, but the last to the address size, so the section's size
// is a multiple of its alignment; to the address size in .debug_frame.
void pad(Emitter& out, const FrameFormat& format, bool last) {
	size_t const boundary = format.eh && !last ? kOffsetSize : static_cast<size_t>(format.addressSize);
	while (out.size() % boundary != 0) {
		out.u8(kCfaNop);
	}
}

void cie(Emitter& out, const FrameFormat& format) {
	size_t const length = out.length();
	out.fixed(format.eh ? 0 : kDebugCieId, kOffsetSize);
	out.u8(format.eh ? kEhVersion : kDebugFrameVersion);
	out.string(format.eh ? "zR" : "");
	if (!format.eh) {
		out.u8(static_cast<unsigned>(format.addressSize));
		out.u8(0); // segment selector size
	}
	out.uleb(static_cast<uint64_t>(format.rules.codeAlign));
	out.sleb(format.rules.dataAlign);
	out.uleb(static_cast<uint64_t>(format.rules.returnColumn));
	if (format.eh) {
		out.uleb(1); // augmentation data: the FDEs' pointer encoding
		out.u8(kEhPcrelSdata4);
	}
	out.u8(kCfaDefCfa);
	out.uleb(static_cast<uint64_t>(format.rules.cfa));
	out.uleb(static_cast<uint64_t>(format.rules.cfaOffset));
	if (format.rules.returnAt) {
		savedAt(out, format.rules.returnColumn, -*format.rules.returnAt, format);
	}
	pad(out, format, false);
	out.patchLength(length);
}

void fde(Emitter& out, const Frame& frame, const FrameFormat& format, size_t self, bool last) {
	size_t const length = out.length();
	if (format.eh) {
		out.fixed(out.size(), kOffsetSize); // back to the CIE at 0
		out.reference(kOffsetSize, DebugReference::Target::code, frame.section, static_cast<int64_t>(frame.start));
		out.markPcRelative();
		out.fixed(frame.end - frame.start, kOffsetSize);
		out.uleb(0); // no augmentation data
	} else {
		out.reference(kOffsetSize, DebugReference::Target::debug, self, 0);
		out.reference(format.addressSize, DebugReference::Target::code, frame.section,
		              static_cast<int64_t>(frame.start));
		out.fixed(frame.end - frame.start, format.addressSize);
	}
	size_t location = frame.start;
	for (const FrameRule& frameRule : frame.rules) {
		if (frameRule.offset != location) {
			advance(out, (frameRule.offset - location) / static_cast<size_t>(format.rules.codeAlign));
			location = frameRule.offset;
		}
		rule(out, frameRule, format);
	}
	pad(out, format, last);
	out.patchLength(length);
}

DebugSection frameSection(const Bom& bom, const FrameFormat& format, size_t self) {
	Emitter out(format.eh ? ".eh_frame" : ".debug_frame", bom.machine.description.byteOrder);
	cie(out, format);
	for (size_t index = 0; index < bom.frames.size(); ++index) {
		fde(out, bom.frames[index], format, self, index + 1 == bom.frames.size());
	}
	DebugSection section = out.take();
	section.allocated = format.eh;
	section.alignment = static_cast<size_t>(format.addressSize);
	return section;
}

} // namespace

std::vector<DebugSection> buildFrames(const Bom& bom, size_t first) {
	std::string problem;
	std::optional<ptasm::UnwindRules> const rules = ptasm::unwindRules(bom.machine, problem);
	if (bom.frames.empty() || !rules) {
		return {};
	}
	FrameFormat format{.addressSize = dwarfAddressSize(bom.machine.description.addressBits), .rules = *rules};
	std::vector<DebugSection> sections;
	if (bom.ehFrame) {
		sections.push_back(frameSection(bom, format, first));
	}
	if (bom.debugFrame) {
		format.eh = false;
		sections.push_back(frameSection(bom, format, first + sections.size()));
	}
	return sections;
}

