# Product

<!-- impeccable:product-schema 1 -->

## Platform

adaptive

## Users

People reading EPUB and XTC books on FreeInk-based E-Ink readers, including button-only Xteink X3/X4 and touch EEGOREAD A4 devices.

## Product Purpose

Lemur.ink is an independent CrossPoint fork focused on a lightweight, high-performance reading experience with constrained embedded resources.

## Positioning

The firmware shares native reader, storage, and UI code across device profiles while keeping the ESP32-C3 without PSRAM as a supported baseline.

## Operating Context

Native C++20 firmware built with PlatformIO and exercised through SDL simulators. Layouts support touch and mapped physical buttons, safe-area insets, and all four orientations where applicable.

## Capabilities and Constraints

Preserve real book covers, metadata, reading progress, sleep modes, input ownership, and existing navigation. Hardware access remains in the HAL and pinned FreeInk SDK. Physical E-Ink checks require human evidence.

## Brand Commitments

The visible project name is Lemur.ink. The supplied horizontal and square Lemur marks, thin striped tail, and sleeping Lemur illustration are binding assets. The approved references are `.screenshots/01-start.png` through `.screenshots/07-wygaszacz.png`.

## Evidence on Hand

Brand sources live in `docs/images/brand/` and `.screenshots/assets/`. The redesign brief is `.screenshots/README.md`. Existing UI regression scenarios live in `tests/ui.py`.

## Product Principles

Preserve reading workflows and real device data. Reuse shared UI components. Keep constrained C3 builds viable. Verify visual changes on every affected device class.
