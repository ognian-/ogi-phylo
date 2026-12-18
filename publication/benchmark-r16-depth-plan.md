# R16 frozen sweep experiment

This prospective comparison uses the R15 d3-tail and d4-tail proof and
checkpoint pairs, each independently restored at the opening of every
arm. All arms use four calls to the paid-parent incidence separator.
The parent cursors persist across the four calls. The only refresh comes
from a completed fit. Empty batches advance the cursors without pricing.

| Arm | Calls per batch | Maximum new fits | Menu per batch |
|---|---:|---:|---|
| 4-all | 4 | 1 | All fresh incidences |
| 1-all | 1 | 4 | All fresh incidences |
| 2-all | 2 | 2 | All fresh incidences |
| 4-first | 4 | 1 | First 64 fresh incidences |
| 4-direct | 4 | 1 | 64 largest deficits at the checked opening cover |

The direct score uses the R15 repair at 100 billion ticks per unit.
Enumeration breaks ties. Admission retains enumeration order. The full,
first and direct four-call menus share the same opening, separation
order and exact identity filter. Every selected row is reconstructed.

Use fast pricing with incremental extensions and record history. The
cap per trial is 180 billion work units for d3 and 90 billion for d4.
Both receive 120 billion verification units, 4 GiB and 1,800 seconds.
A capped trial stays in the report. An independently replayed proof
strictly above the R15 tail is the first endpoint of interest. Report
the stronger historical bound separately. Count a history frame as
packing evidence only. Compare full-trajectory work, verification, peak
bytes, exact rational packing and first within-run crossing of the
starting floor. Diagnostic runs on R15 d4-base are separate.
