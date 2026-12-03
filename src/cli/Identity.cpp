#include "ptasm/cli/Identity.h"
#include "ptasm/cpu/Cpu.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

using Word = std::uint32_t;
constexpr size_t kHashWords = 8;
constexpr size_t kRoundCount = 64;
using Hash = std::array<Word, kHashWords>;

// FIPS 180-4's SHA-256: its round constants, the first 32 bits of the
// fractional parts of the cube roots of the first 64 primes, and its
// initial hash, those of the square roots of the first 8.
constexpr std::array<Word, kRoundCount> kRounds{
	0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
	0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
	0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
	0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
	0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
	0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
	0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
	0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
constexpr Hash kInitial{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                        0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};

constexpr size_t kBlockBytes = 64;
constexpr size_t kBlockWords = 16;
constexpr size_t kWordBytes = 4;
constexpr size_t kLengthBytes = 8;
constexpr unsigned kByteBits = 8;
constexpr unsigned kWordBits = 32;
constexpr unsigned kNibbleBits = 4;
constexpr Word kNibbleMask = 0xF;
constexpr std::uint8_t kPadMarker = 0x80;
constexpr size_t kShownHexDigits = 16;

// The rotations and shifts of FIPS 180-4 §4.1.2's four mixing functions.
struct Mix {
	unsigned first;
	unsigned second;
	unsigned third;
	bool shiftThird; // the third is a shift, not a rotation
};
constexpr Mix kSmall0{.first = 7, .second = 18, .third = 3, .shiftThird = true};
constexpr Mix kSmall1{.first = 17, .second = 19, .third = 10, .shiftThird = true};
constexpr Mix kBig0{.first = 2, .second = 13, .third = 22, .shiftThird = false};
constexpr Mix kBig1{.first = 6, .second = 11, .third = 25, .shiftThird = false};
// The schedule's earlier words each new one is made from.
constexpr size_t kBack2 = 2;
constexpr size_t kBack7 = 7;
constexpr size_t kBack15 = 15;

constexpr Word rotr(Word value, unsigned count) {
	return (value >> count) | (value << (kWordBits - count));
}

constexpr Word mix(Word word, const Mix& how) {
	return rotr(word, how.first) ^ rotr(word, how.second) ^ (how.shiftThird ? word >> how.third : rotr(word, how.third));
}

// One 64-byte block into the hash.
void compress(Hash& hash, std::span<const std::uint8_t> block) {
	std::array<Word, kRoundCount> schedule{};
	for (size_t index = 0; index < kBlockWords; ++index) {
		Word word = 0;
		for (std::uint8_t const byte : block.subspan(index * kWordBytes, kWordBytes)) {
			word = (word << kByteBits) | byte;
		}
		schedule.at(index) = word;
	}
	for (size_t index = kBlockWords; index < kRoundCount; ++index) {
		schedule.at(index) = mix(schedule.at(index - kBack2), kSmall1) + schedule.at(index - kBack7) +
		                     mix(schedule.at(index - kBack15), kSmall0) + schedule.at(index - kBlockWords);
	}
	Hash work = hash;
	for (size_t index = 0; index < kRoundCount; ++index) {
		auto& [first, second, third, fourth, fifth, sixth, seventh, eighth] = work;
		Word const choose = (fifth & sixth) ^ (~fifth & seventh);
		Word const majority = (first & second) ^ (first & third) ^ (second & third);
		Word const sum1 = eighth + mix(fifth, kBig1) + choose + kRounds.at(index) + schedule.at(index);
		Word const sum2 = mix(first, kBig0) + majority;
		work = {sum1 + sum2, first, second, third, fourth + sum1, fifth, sixth, seventh};
	}
	for (size_t index = 0; index < kHashWords; ++index) {
		hash.at(index) += work.at(index);
	}
}

} // namespace

std::string sha256Hex(std::string_view data) {
	std::vector<std::uint8_t> message(data.begin(), data.end());
	std::uint64_t const bits = static_cast<std::uint64_t>(data.size()) * kByteBits;
	message.push_back(kPadMarker);
	while (message.size() % kBlockBytes != kBlockBytes - kLengthBytes) {
		message.push_back(0);
	}
	for (size_t shift = kLengthBytes; shift-- > 0;) {
		message.push_back(static_cast<std::uint8_t>(bits >> (shift * kByteBits)));
	}
	Hash hash = kInitial;
	std::span<const std::uint8_t> const all(message);
	for (size_t offset = 0; offset < all.size(); offset += kBlockBytes) {
		compress(hash, all.subspan(offset, kBlockBytes));
	}
	constexpr std::string_view kDigits = "0123456789abcdef";
	std::string hex;
	for (Word const word : hash) {
		for (unsigned shift = kWordBits; shift > 0;) {
			shift -= kNibbleBits;
			hex += kDigits.at((word >> shift) & kNibbleMask);
		}
	}
	return hex;
}

std::string identity(const LoadedCpu& loaded) {
	std::string text = std::string("ptasm ") + PTASM_VERSION + " (" + PTASM_COMMIT + "); machine " +
	                   loaded.machine.cpuName;
	if (!loaded.models.empty()) {
		text += " (model " + (loaded.model.empty() ? loaded.machine.cpuName : loaded.model) + ")";
	}
	return text + " sha256:" + sha256Hex(loaded.json.dump(2) + "\n").substr(0, kShownHexDigits);
}
