# Compliance map

Each clause and practice of the standards a qualifying organisation
applies to ptasm, by number and public title, against the ptasm
documents that address it. It **lists coverage; it doesn't claim
compliance**: whether a document meets a clause is the organisation's
judgement, made with the standard's own text, which isn't reproduced
here. "Left" says what ptasm doesn't provide: the integrator's part, or
a gap in ptasm's own process.

The standards are cited by ID and short title only. The titles come from
public sources: Eclipse S-CORE's process description (Apache-2.0), the
publishers' free previews, and public articles where neither has one;
check them against the standards themselves before relying on them. A
title shown as "--" has no public source. `scripts/compliance.py` checks
that every clause and practice in scope below appears exactly once and
that every document named exists (`ctest`, `compliance-map`).

The documents: `docs/REQUIREMENTS.md`, `docs/SPEC.md`,
`docs/ARCHITECTURE.md`, `docs/VERIFICATION.md`, `docs/CONFIGURATION.md`,
`docs/PROCESS.md`, `docs/SAFETY_MANUAL.md`, `docs/KNOWN_DEFECTS.md`,
`SECURITY.md`, `CHANGELOG.md`, and in `docs/qualification/`:
`TCL-ANALYSIS.md`, `TOOLS.md`, `TRACE.md`, `CHANGES.md`,
`CYBERSECURITY.md`, `sbom.cdx.json`, and each release's
verification report; the validation kit is `scripts/validate.py`.

## ISO 26262-8:2018, clause 11: confidence in the use of software tools

Mapped by sub-clause; the requirement paragraphs under each (11.4.4.1 to
11.4.9.2) follow their sub-clause.

| ID | Title | ptasm provides | Left |
|---|---|---|---|
| 11.4.1 | -- | -- | Read the standard: no public title. |
| 11.4.2 | Validity of predetermined Tool Confidence Level or qualification | `docs/SAFETY_MANUAL.md` (the assumptions of use a classification rests on); `docs/qualification/TCL-ANALYSIS.md` | The integrator decides whether a classification or qualification still holds for its version and use. |
| 11.4.3 | Software tool compliance with its evaluation criteria or its qualification | `docs/SAFETY_MANUAL.md` (AoU-1: a published version, recorded); `docs/KNOWN_DEFECTS.md` by version | The integrator's record that the tool in use is the one evaluated. |
| 11.4.4 | Planning of usage of a software tool | `docs/SAFETY_MANUAL.md` (intended use, assumptions of use); `docs/qualification/TOOLS.md`; `docs/CONFIGURATION.md` | The usage plan is the integrator's. |
| 11.4.5 | Evaluation of a software tool by analysis | `docs/qualification/TCL-ANALYSIS.md`: use cases, malfunctions, TI and TD per use case, `ptbsp`'s (UC5) among them | A starting point: the integrator completes and owns the TCL. |
| 11.4.6 | Qualification of a software tool | `docs/qualification/TCL-ANALYSIS.md`, "Toward qualification" | The integrator chooses the methods by ASIL. |
| 11.4.7 | Increased confidence from use | `docs/KNOWN_DEFECTS.md` and `docs/qualification/CHANGES.md` (the history such an argument needs) | Not claimed: ptasm is young. |
| 11.4.8 | Evaluation of the tool development process | `docs/VERIFICATION.md`, `docs/PROCESS.md`, `docs/CONFIGURATION.md`, `docs/qualification/CHANGES.md`, this map | The evaluation is the integrator's; the level-2 gaps below. |
| 11.4.9 | Validation of the software tool | `docs/SPEC.md` and `docs/qualification/TRACE.md` (each requirement and its tests); `docs/VERIFICATION.md`; each release's verification report; `scripts/validate.py` in the integrator's setup; `docs/KNOWN_DEFECTS.md` | Running the kit on the integrator's own objects, boards and setup. |
| 11.5.1 | -- (a work product) | Inputs: `docs/qualification/TCL-ANALYSIS.md`, `docs/SAFETY_MANUAL.md` | The work product is the integrator's. |
| 11.5.2 | -- (a work product) | The validation kit's report, in the shape of Eclipse S-CORE's Tool Verification Report, pre-filled; the verification report; `docs/KNOWN_DEFECTS.md` | The integrator completes it. |

## IEC 61508-3:2010, 7.4.4: requirements for support tools

7.4.4's paragraphs have no public headings; they are grouped as a public
source groups them. Check each against the standard.

| ID | Title | ptasm provides | Left |
|---|---|---|---|
| 7.4.4.1-7.4.4.6 | -- (selecting tools by class, T1 to T3) | `docs/qualification/TCL-ANALYSIS.md` (in ISO 26262's terms); `docs/SAFETY_MANUAL.md` | ptasm's output, and `ptbsp`'s files, become the item's code, so the integrator classes both, likely T3; the class's evidence below. |
| 7.4.4.7 | -- (validation of the tool) | As ISO 26262-8 11.4.9 | As 11.4.9. |
| 7.4.4.8-7.4.4.14 | -- | -- | Not mapped: no public source says what they ask. |
| 7.4.4.15-7.4.4.19 | -- (configuration management of tools) | `docs/CONFIGURATION.md` (versions, signed tags, dependencies); `docs/qualification/TOOLS.md`; `docs/qualification/sbom.cdx.json`; ptasm's identity in its output (SPEC §8) | Recording the version used for each item build (AoU-1). |

## Automotive SPICE 4.0: the processes

### SWE.1 Software Requirements Analysis

| ID | Title | ptasm provides | Left |
|---|---|---|---|
| SWE.1.BP1 | Specify software requirements | `docs/REQUIREMENTS.md` (REQ-n), refined by `docs/SPEC.md` (SPEC-AREA-n) | |
| SWE.1.BP2 | Structure software requirements | REQUIREMENTS' four groups; SPEC's thirteen areas | |
| SWE.1.BP3 | Analyze software requirements | SPEC's statements each testable or marked inspection | SPEC's formalisation with the maintainer is in progress (questionnaires, reviews). |
| SWE.1.BP4 | Analyze the impact on the operating environment | `docs/SAFETY_MANUAL.md`; `docs/qualification/CYBERSECURITY.md` | |
| SWE.1.BP5 | Ensure consistency and establish bidirectional traceability | `docs/qualification/TRACE.md`: REQ to SPEC areas, SPEC IDs to tests, checked by `spec-trace` | REQ to SPEC is by area, not by ID. |
| SWE.1.BP6 | Communicate agreed software requirements and impact on the operating environment | Published with each release; `CHANGELOG.md` | |

### SWE.2 Software Architectural Design

| ID | Title | ptasm provides | Left |
|---|---|---|---|
| SWE.2.BP1 | Specify static aspects of the software architecture | `docs/ARCHITECTURE.md` §2, §3, §10 (elements, interfaces, ARCH-n) | |
| SWE.2.BP2 | Specify dynamic aspects of the software architecture | `docs/ARCHITECTURE.md` §1 (the pipeline), §4 (the passes and their invariants) | |
| SWE.2.BP3 | Analyze software architecture | `docs/ARCHITECTURE.md` §5 (boundaries), §9 (key decisions); each design decision in its plan item | No separate analysis document. |
| SWE.2.BP4 | Ensure consistency and establish bidirectional traceability | ARCH-n to SPEC areas, and every source file to one element, checked by `spec-trace` | |
| SWE.2.BP5 | Communicate agreed software architecture | Published; read against the code before each release (`ROADMAP.md`) | |

### SWE.3 Software Detailed Design and Unit Construction

| ID | Title | ptasm provides | Left |
|---|---|---|---|
| SWE.3.BP1 | Specify the static aspects of the detailed design | The public headers (`include/ptasm/`); `libptasm`'s generated API documentation (the `docs` preset), every declaration documented | The assembler's own headers aren't in the generated documentation yet. |
| SWE.3.BP2 | Specify dynamic aspects of the detailed design | `docs/ARCHITECTURE.md` §4; `docs/BOM.md` | Gap: no unit-level dynamic design beyond the code. |
| SWE.3.BP3 | Develop software units | `src/`; `CONTRIBUTING.md` (style, comments); clang-tidy with no findings | |
| SWE.3.BP4 | Ensure consistency and establish bidirectional traceability | Units to elements: ARCHITECTURE §10; units to tests: one doctest suite per area | Unit to test is by suite, not by unit. |
| SWE.3.BP5 | Communicate agreed software detailed design and developed software units | Published source and headers | |

### SWE.4 Software Unit Verification

| ID | Title | ptasm provides | Left |
|---|---|---|---|
| SWE.4.BP1 | Specify software unit verification measures | `docs/VERIFICATION.md` §1, §3; `tests/test_*.cpp` | |
| SWE.4.BP2 | Select software unit verification measures | `docs/VERIFICATION.md` §2 (the tiers) | |
| SWE.4.BP3 | Verify software units | `scripts/verify.sh`: every change, under `test` and `asan` (at least the unit suites); every test under both at each release | |
| SWE.4.BP4 | Ensure consistency and establish bidirectional traceability | Tests cite the SPEC requirements they check (`docs/qualification/TRACE.md`) | |
| SWE.4.BP5 | Summarize and communicate results | Each release's verification report | |

### SWE.5 Software Component Verification and Integration Verification

| ID | Title | ptasm provides | Left |
|---|---|---|---|
| SWE.5.BP1 | Specify software integration verification measures | `docs/VERIFICATION.md` §1; `tests/cmake/` | |
| SWE.5.BP2 | Specify verification measures for verifying software component behavior | `docs/VERIFICATION.md` §1; the reference comparisons, link and emulator tests | |
| SWE.5.BP3 | Select verification measures | `docs/VERIFICATION.md` §2; which tests run follows the tools found (the report lists any not run) | |
| SWE.5.BP4 | Integrate software elements and perform integration verification | The build and `ctest`, every change | |
| SWE.5.BP5 | Perform software component verification | The same | |
| SWE.5.BP6 | Ensure consistency and establish bidirectional traceability | `docs/qualification/TRACE.md` | |
| SWE.5.BP7 | Summarize and communicate results | Each release's verification report | |

### SWE.6 Software Verification

| ID | Title | ptasm provides | Left |
|---|---|---|---|
| SWE.6.BP1 | Specify verification measures for software verification | Every SPEC statement's tests or inspection mark | |
| SWE.6.BP2 | Select verification measures | `docs/VERIFICATION.md` §2: the release tier | |
| SWE.6.BP3 | Verify the integrated software | `scripts/verify.sh --release`; `scripts/validate.py` in the integrator's setup | |
| SWE.6.BP4 | Ensure consistency and establish bidirectional traceability | `docs/qualification/TRACE.md`: REQ, SPEC, tests | |
| SWE.6.BP5 | Summarize and communicate results | Each release's verification report; the validation kit's report | |

### SUP.1 Quality Assurance

| ID | Title | ptasm provides | Left |
|---|---|---|---|
| SUP.1.BP1 | Ensure independence of quality assurance | -- | Gap: no independent quality assurance (`docs/VERIFICATION.md` §4). |
| SUP.1.BP2 | Define criteria for quality assurance | `CONTRIBUTING.md`; `docs/VERIFICATION.md` §4 | |
| SUP.1.BP3 | Assure quality of work products | Automatic checks on every change: the trace, the change record, the SBOM, the plan's tables, the man page, clang-tidy | Documents are checked mechanically, not reviewed by a second person. |
| SUP.1.BP4 | Assure quality of process activities | The change record's check (every closed item names its requirements and tests); the release procedure | |
| SUP.1.BP5 | Summarize and communicate quality assurance activities and results | Each release's verification report | |
| SUP.1.BP6 | Ensure resolution of non-conformances | A failing check stops the commit or the release | |
| SUP.1.BP7 | Escalate non-conformances | -- | Gap: one maintainer, no escalation path. |

### SUP.8 Configuration Management

| ID | Title | ptasm provides | Left |
|---|---|---|---|
| SUP.8.BP1 | Identify configuration items | `docs/CONFIGURATION.md` §1 | |
| SUP.8.BP2 | Define configuration item properties | `docs/CONFIGURATION.md` §1, §2 | |
| SUP.8.BP3 | Establish configuration management | git; `docs/CONFIGURATION.md` | |
| SUP.8.BP4 | Control modifications | `docs/PROCESS.md` §2; `CONTRIBUTING.md` | |
| SUP.8.BP5 | Establish baselines | `docs/CONFIGURATION.md` §3: signed release tags, the release commit | |
| SUP.8.BP6 | Summarize and communicate configuration status | `CHANGELOG.md`; `docs/qualification/CHANGES.md`; the plan's tables | |
| SUP.8.BP7 | Ensure completeness and consistency | `ctest`'s checks of the generated documents (trace, record, SBOM, man page, plan tables) | |
| SUP.8.BP8 | Verify backup and recovery mechanisms availability | -- | Gap: the public repository holds every release; the development history's backup isn't documented. |

### SUP.9 Problem Resolution Management

| ID | Title | ptasm provides | Left |
|---|---|---|---|
| SUP.9.BP1 | Identify and record the problem | `SECURITY.md`; `docs/PROCESS.md` §1 (the issue logs) | |
| SUP.9.BP2 | Determine the cause and the impact of the problem | Each issue's cause; `docs/KNOWN_DEFECTS.md` (kind, versions affected, how to tell) | |
| SUP.9.BP3 | Authorize urgent resolution action | -- | Gap: no urgent path beyond the next release. |
| SUP.9.BP4 | Raise alert notifications | `docs/KNOWN_DEFECTS.md`; the CHANGELOG's "Output changes" | No notice to users beyond the release. |
| SUP.9.BP5 | Initiate problem resolution | `docs/PROCESS.md` §1 | |
| SUP.9.BP6 | Track problems to closure | Each issue's status and release; `docs/qualification/CHANGES.md` | |
| SUP.9.BP7 | Report the status of problem resolution activities | `docs/KNOWN_DEFECTS.md`; `docs/qualification/CHANGES.md` | |

### SUP.10 Change Request Management

| ID | Title | ptasm provides | Left |
|---|---|---|---|
| SUP.10.BP1 | Identify and record the change requests | GitHub issues; the plan's items (`docs/PROCESS.md` §2) | |
| SUP.10.BP2 | Analyze and assess change requests | Each plan item's design and decisions | |
| SUP.10.BP3 | Approve change requests before implementation | Design first (`CONTRIBUTING.md`); the plan's statuses | |
| SUP.10.BP4 | Establish bidirectional traceability | `docs/qualification/CHANGES.md`: each change's requirements and tests | Before 0.2.5, requirements weren't recorded. |
| SUP.10.BP5 | Confirm the implementation of change requests | The tiers; each closed item's "Verified by" | |
| SUP.10.BP6 | Track change requests to closure | The plan's statuses and tables; `docs/qualification/CHANGES.md` | |

### MAN.3 Project Management

| ID | Title | ptasm provides | Left |
|---|---|---|---|
| MAN.3.BP1 | Define the scope of work | `ROADMAP.md`'s goals; each release's README | |
| MAN.3.BP2 | Define project life cycle | Releases V.R.m; `docs/VERIFICATION.md` §2 | |
| MAN.3.BP3 | Evaluate feasibility of the project | Design conversations before code; surveys before a release | Not recorded as a feasibility evaluation. |
| MAN.3.BP4 | Define and monitor work packages | Epics, Tickets, Addenda, with statuses (`docs/PROCESS.md` §3) | |
| MAN.3.BP5 | Define and monitor project estimates and resources | Items sized when proposed | Gap: effort isn't measured, so estimates aren't monitored. |
| MAN.3.BP6 | Define and monitor required skills, knowledge, and experience | -- | Gap: not defined. |
| MAN.3.BP7 | Define and monitor project interfaces and agreed commitments | -- | Gap: no commitments to others are recorded. |
| MAN.3.BP8 | Define and monitor project schedule | Each release's README; `ROADMAP.md`'s releases | |
| MAN.3.BP9 | Ensure consistency | `ticket-tracker-in-sync`; the change record's check | |
| MAN.3.BP10 | Review and report progress of the project | The plan's generated tables; `CHANGELOG.md` | |

## Automotive SPICE 4.0: capability level 2

| ID | Title | ptasm provides | Left |
|---|---|---|---|
| GP2.1.1 | Identify the objectives and define a strategy for the performance of the process | `ROADMAP.md`; `docs/VERIFICATION.md`; `docs/PROCESS.md` | |
| GP2.1.2 | Plan the performance of the process | The plan | |
| GP2.1.3 | Determine resource needs | -- | Gap: not defined. |
| GP2.1.4 | Identify and make available resources | `docs/qualification/TOOLS.md` (the tools) | People aren't planned. |
| GP2.1.5 | Monitor and adjust the performance of the process | The plan's statuses | Gap: effort isn't measured (`docs/PROCESS.md` §3). |
| GP2.1.6 | Manage the interfaces between involved parties | -- | Gap: not defined. |
| GP2.2.1 | Define the requirements for the work products | Each document's conventions (IDs, fields, generated tables), checked by `ctest` | |
| GP2.2.2 | Define the requirements for storage and control of the work products | `docs/CONFIGURATION.md` | |
| GP2.2.3 | Identify, store and control the work products | `docs/CONFIGURATION.md`; git; signed tags | |
| GP2.2.4 | Review and adjust work products | DESIGN and ARCHITECTURE read against the code before each release | Gap: no independent review (`docs/PROCESS.md` §3). |

## ISO/SAE 21434:2021

| ID | Title | ptasm provides | Left |
|---|---|---|---|
| 7 | Distributed cybersecurity activities | -- | Not mapped: ptasm is open source with no supplier agreement of its own, as Eclipse S-CORE also leaves it out. An integrator's supplier agreements cover it. |
| 8.3 | Cybersecurity monitoring | `SECURITY.md` (reports in); `docs/qualification/sbom.cdx.json` (the components to watch) | Gap: upstream advisories for the dependencies aren't watched. |
| 8.4 | Cybersecurity event evaluation | `docs/PROCESS.md` §1 (classification) | |
| 8.5 | Vulnerability analysis | `docs/PROCESS.md` §1; `docs/qualification/CYBERSECURITY.md` §2 | |
| 8.6 | Vulnerability management | `SECURITY.md`; `docs/KNOWN_DEFECTS.md`; `docs/qualification/CYBERSECURITY.md` §4 | |
| 13.3 | -- (incident response) | `SECURITY.md` (private reporting) | No incident-response plan beyond the next release. |
| 13.4 | -- (updates) | Releases, the latest maintained (`SECURITY.md`); `docs/CONFIGURATION.md` §3 | |
