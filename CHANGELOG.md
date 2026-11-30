# Changelog

## 0.8.0 — Kawanami (new name, new panel)
- Renamed from "Unofficial Ripples" to **Kawanami**. Only the name shown (AU name "particledots: Kawanami", `Kawanami.component`, `Kawanami.vst3`, `Kawanami-macOS` download) changed.
  Plug-in codes (`aufx` / `URpa` / `Ptdt`), the target name, parameter IDs and the saved-state format are unchanged, so projects saved with Unofficial Ripples find the plug-in under the new name.
  Delete the old `Unofficial Ripples.component` / `.vst3` before installing; the easy installer removes the old `.component`.
- New panel in the Anamnesis "gold sections" look (cosmetic only; no control renamed, reordered, re-ranged or removed). Fixed 760 x 516. Sections RESPONSE, IN, FILTER, OUTPUTS, OUT, FM, ENVELOPE;
  flow lines (audio path, Frequency to the curve's marker, FM amount to Frequency, Envelope source to the ENVELOPE section); knobs that do nothing at the moment are dimmed (still usable).
  The long help paragraph of the old panel moved into the README.
- The panel's fixed artwork is a stored picture; 30 times a second only the live areas are redrawn, and only when something changed.
- Added RipplesCheck (host-less check of control list, saved projects, panel fit, title pixels, drawing cost) and panel pictures to the build workflow; added an AU identity check to the macOS build.
- Status: checks pass on the build machines (127 RipplesCheck checks, 1,536 model checks, 30 whole-plug-in checks). Confirmed by the owner in Logic on both Macs (M4 Mac mini and Intel Mac) on 30 Nov 2026: "everything works", shows under the new name. Old projects not separately reported.

## 0.7.0
- Filter-shape curve on the panel (response formula checked against the model).
