# li_data_xml

- Category: `data`
- Subcategory: `xml`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the data/xml subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `xml_compute(x: i32, y: i32) -> i32` (alias `标记文本计算`): computes the xml metric.
- `xml_verify(x: i32, y: i32, expected: i32) -> i32` (alias `标记文本校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/data/xml/li_data_xml`
- `li pkg test libs/data/xml/li_data_xml`
- `li pkg build libs/data/xml/li_data_xml` (after signing the lockfile)
