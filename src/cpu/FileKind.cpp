#include "ptasm/cpu/FileKind.h"

#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <nlohmann/json.hpp>

namespace ptasm {

namespace {

using Ordered = nlohmann::ordered_json;

// The option that rewrites a file of `kind`, or how to rewrite it by hand.
std::string howToRewrite(FileKind kind) {
	switch (kind) {
	case FileKind::machine:
		return "ptasm --tidy-machine FILE rewrites it";
	case FileKind::system:
		return "ptasm --tidy-system FILE rewrites it";
	case FileKind::board:
	case FileKind::devices:
		return "ptasm --tidy-board FILE rewrites it";
	case FileKind::settings:
		return R"(write "kind": "settings", "schemaVersion": 2 in place of "format": 1)";
	}
	return "";
}

// The keys version 2 renamed in a file of `kind`, for the message that
// refuses a version-1 one.
std::string renamedKeys(FileKind kind) {
	switch (kind) {
	case FileKind::system:
		return R"(; "cpu" is "machine", a field's "bits": [hi, lo] is "bits": width with "lsb": lo, )"
		       R"("readOnly": true is "access": "r", and a register's "access" is "privilege")";
	case FileKind::board:
		return R"(; "processor" is "machine", and a device's "irq" is "interrupts" and its "props" "properties")";
	case FileKind::devices:
		return R"(; a type's "props" is "properties")";
	case FileKind::machine:
	case FileKind::settings:
		break;
	}
	return "";
}

// `object` with `from` renamed `to`, in its place; unchanged without it.
void rename(Ordered& object, std::string_view from, std::string_view to) {
	if (!object.is_object() || !object.contains(from)) {
		return;
	}
	Ordered result = Ordered::object();
	for (const auto& [key, value] : object.items()) {
		result[key == from ? std::string(to) : key] = value;
	}
	object = std::move(result);
}

// "readOnly": true as "access": "r", in its place; false is the default.
void readOnlyAsAccess(Ordered& object) {
	if (!object.is_object() || !object.contains("readOnly") || !object.at("readOnly").is_boolean()) {
		return;
	}
	bool const readOnly = object.at("readOnly").get<bool>();
	Ordered result = Ordered::object();
	for (const auto& [key, value] : object.items()) {
		if (key != "readOnly") {
			result[key] = value;
		} else if (readOnly) {
			result["access"] = "r";
		}
	}
	object = std::move(result);
}

// A system field's "bits": [hi, lo] as "bits": width, "lsb": lo.
void placeAsWidth(Ordered& field) {
	if (!field.is_object() || !field.contains("bits")) {
		return;
	}
	const Ordered& bits = field.at("bits");
	if (!bits.is_array() || bits.size() != 2 || !bits[0].is_number_integer() || !bits[1].is_number_integer()) {
		return;
	}
	int const high = bits[0].get<int>();
	int const low = bits[1].get<int>();
	Ordered result = Ordered::object();
	for (const auto& [key, value] : field.items()) {
		if (key == "bits") {
			result["bits"] = high - low + 1;
			result["lsb"] = low;
		} else {
			result[key] = value;
		}
	}
	field = std::move(result);
}

void upgradeSystem(Ordered& file) {
	rename(file, "cpu", "machine");
	if (!file.contains("registers") || !file.at("registers").is_object()) {
		return;
	}
	for (Ordered& entry : file.at("registers")) {
		if (entry.is_object() && entry.contains("access") && entry.at("access").is_object()) {
			rename(entry, "access", "privilege");
		}
		readOnlyAsAccess(entry);
		if (entry.is_object() && entry.contains("fields") && entry.at("fields").is_object()) {
			for (Ordered& field : entry.at("fields")) {
				placeAsWidth(field);
				readOnlyAsAccess(field);
			}
		}
	}
}

void upgradeDevices(Ordered& file, bool board) {
	if (board) {
		rename(file, "processor", "machine");
	}
	if (!file.contains("devices") || !file.at("devices").is_object()) {
		return;
	}
	for (Ordered& device : file.at("devices")) {
		rename(device, "props", "properties");
		if (board) {
			rename(device, "irq", "interrupts");
		}
	}
}

} // namespace

std::string_view kindName(FileKind kind) {
	switch (kind) {
	case FileKind::machine:
		return "machine";
	case FileKind::system:
		return "system";
	case FileKind::board:
		return "board";
	case FileKind::devices:
		return "devices";
	case FileKind::settings:
		return "settings";
	}
	return "";
}

std::string kindTitle(FileKind kind) {
	return kind == FileKind::devices ? "device catalogue" : std::string(kindName(kind)) + " file";
}

std::optional<std::string> versionProblem(const nlohmann::json& file, FileKind kind) {
	if (!file.is_object()) {
		return std::nullopt;
	}
	bool const oldKey = (kind == FileKind::system && file.contains("cpu")) ||
	                    (kind == FileKind::board && file.contains("processor"));
	if (file.contains("format") || (oldKey && !file.contains("schemaVersion"))) {
		return std::format(R"(written in {} version 1; ptasm {} reads "kind": "{}", "schemaVersion": {}{}: {})",
		                   kindTitle(kind), PTASM_VERSION, kindName(kind), kSchemaVersion, renamedKeys(kind),
		                   howToRewrite(kind));
	}
	if (file.contains("kind")) {
		const nlohmann::json& given = file.at("kind");
		if (!given.is_string() || given.get<std::string>() != kindName(kind)) {
			return std::format(R"("kind" is {}, but this is read as a {}: "kind": "{}")", given.dump(), kindTitle(kind),
			                   kindName(kind));
		}
	}
	if (file.contains("schemaVersion")) {
		const nlohmann::json& version = file.at("schemaVersion");
		if (!version.is_number_integer() || version.get<long long>() < kSchemaVersion) {
			return std::format(R"("schemaVersion" must be {}: the {} version this ptasm reads, not {})", kSchemaVersion,
			                   kindTitle(kind), version.dump());
		}
		if (version.get<long long>() > kSchemaVersion) {
			return std::format("written in {} version {}; ptasm {} reads version {} and earlier, so it needs a later "
			                   "ptasm",
			                   kindTitle(kind), version.dump(), PTASM_VERSION, kSchemaVersion);
		}
	}
	return std::nullopt;
}

std::optional<FileKind> kindOf(const Ordered& file) {
	if (!file.is_object()) {
		return std::nullopt;
	}
	if (file.contains("kind") && file.at("kind").is_string()) {
		for (FileKind const kind :
		     {FileKind::machine, FileKind::system, FileKind::board, FileKind::devices, FileKind::settings}) {
			if (file.at("kind").get<std::string>() == kindName(kind)) {
				return kind;
			}
		}
		return std::nullopt;
	}
	if (file.contains("cpu") || file.contains("exceptions") || file.contains("privilege")) {
		return FileKind::system;
	}
	if (file.contains("processor") || file.contains("memory")) {
		return FileKind::board;
	}
	if (file.contains("defaults")) {
		return FileKind::settings;
	}
	if (file.contains("devices")) {
		return FileKind::devices;
	}
	if (file.contains("cpuName") || file.contains("instructions") || file.contains("include") ||
	    file.contains("models")) {
		return FileKind::machine;
	}
	return std::nullopt;
}

Ordered upgraded(const Ordered& file, FileKind kind) {
	if (!file.is_object()) {
		return file;
	}
	Ordered body = file;
	{
		switch (kind) {
		case FileKind::system:
			upgradeSystem(body);
			break;
		case FileKind::board:
			upgradeDevices(body, true);
			break;
		case FileKind::devices:
			upgradeDevices(body, false);
			break;
		case FileKind::machine:
		case FileKind::settings:
			break;
		}
	}
	Ordered result = Ordered::object();
	if (body.contains("$schema")) {
		result["$schema"] = body.at("$schema");
	}
	result["kind"] = kindName(kind);
	result["schemaVersion"] = kSchemaVersion;
	for (const auto& [key, value] : body.items()) {
		if (key != "$schema" && key != "format" && key != "kind" && key != "schemaVersion") {
			result[key] = value;
		}
	}
	return result;
}

} // namespace ptasm
