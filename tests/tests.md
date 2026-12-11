# Shell/90 Tests

Each test is a bash script in a subdirectory of `tests`. Files with the extensions `.sh` are executed automatically and are expected to return 0.

To write a new test, create a script and use `source` to bring in any definitions (usually in one file called `_helper_`).

A script called `_init_` is responsible for building any executables needed for the test. It should not execute the tests.

> Tests are considered code, so they should have copyright notices.
> Use SPDX style for the license.
