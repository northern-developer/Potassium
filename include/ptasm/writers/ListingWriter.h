#pragma once
#include <string>
#include <utility>

#include "ptasm/writers/ObjectWriter.h"

// -l: a side-by-side hex-address/mnemonic listing, beside Bom::sourceLines;
// first `header` (ptasm's identity) and a blank line, when there is one.
class ListingWriter : public ObjectWriter {
public:
	explicit ListingWriter(std::string header = {}) : header(std::move(header)) {}
	void write(const Bom& bom, std::ostream& out) const override;

private:
	std::string header;
};
