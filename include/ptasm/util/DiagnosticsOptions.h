#pragma once

// --diagnostics-format and --fatal-warnings, as ptasm takes them, for the
// tools beside it (ptbsp, ptsim; plan 0.3:E18.T62's N9). Header-only: it
// needs CLI11, which libptasm doesn't.

#include <string>

#include <CLI/CLI.hpp>

#include "ptasm/assembler/Diagnostics.h"

namespace ptasm {

/// The two options' values.
struct DiagnosticsOptions {
    std::string format = "text"; ///< --diagnostics-format
    bool fatalWarnings = false; ///< --fatal-warnings
};

/// Adds the two options to `app`, with ptasm's help.
inline void addDiagnosticsOptions(CLI::App& app, DiagnosticsOptions& options) {
    app.add_option("--diagnostics-format", options.format,
                   "How warnings and errors are written: text (the default), json (one object per line) or sarif "
                   "(one SARIF 2.1.0 log)")
        ->check(CLI::IsMember({"text", "json", "sarif"}));
    app.add_flag("--fatal-warnings", options.fatalWarnings,
                 "Every warning is an error: nothing is written and the run exits 1 (GNU as's option)");
}

/// `options`, given to `diagnostics` before anything is reported.
inline void applyDiagnosticsOptions(const DiagnosticsOptions& options, Diagnostics& diagnostics) {
    diagnostics.setFormat(diagnosticsFormatOf(options.format));
    diagnostics.setFatalWarnings(options.fatalWarnings);
}

} // namespace ptasm
