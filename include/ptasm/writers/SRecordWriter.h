#pragma once
#include <cstddef>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ptasm/writers/RecordWriter.h"

// -f srec: Motorola S-record. An S0 header holding `header` (ptasm's
// identity; empty without one), one data record per line (split where it
// would exceed 250 bytes), then the matching terminator. The file's highest
// address picks one width for all of its records: S1/S9 (16-bit), S2/S8
// (24-bit) or S3/S7 (32-bit).
class SRecordWriter : public RecordWriter {
public:
	explicit SRecordWriter(std::string header = {}) : header(std::move(header)) {}

protected:
	[[nodiscard]] std::string_view formatName() const override { return "srec"; }
	[[nodiscard]] size_t maxRecordBytes() const override;
	void writeRecords(const std::vector<Record>& records, std::ostream& out) const override;

private:
	std::string header;
};
