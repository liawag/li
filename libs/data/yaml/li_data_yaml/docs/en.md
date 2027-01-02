# li_data_yaml

- Category: `data`
- Subcategory: `yaml`
- Version: 0.1.0
- License: Apache-2.0 OR MIT

## Purpose

This package owns the data/yaml subcategory in the official `li` library. It provides deterministic integer metric computation and verification entry points used for the coverage matrix semantic smoke, unit tests, and integration tests.

## Public API

- `yaml_compute(x: i32, y: i32) -> i32` (alias `配置文本计算`): computes the yaml metric.
- `yaml_verify(x: i32, y: i32, expected: i32) -> i32` (alias `配置文本校验`): verifies the expected result (1 if matched, 0 otherwise).

## Verification

- `li manifest check libs/data/yaml/li_data_yaml`
- `li pkg test libs/data/yaml/li_data_yaml`
- `li pkg build libs/data/yaml/li_data_yaml` (after signing the lockfile)
