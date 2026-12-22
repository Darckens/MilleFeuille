# Security policy

## Supported versions

Only the latest commit on `main` receives security fixes.

## Reporting a vulnerability

Please do not open a public issue for a security problem. Use the "Report a vulnerability" button in the
Security tab of this repository to open a private advisory.

Include the commit, the impact, and the steps or the workbook needed to reproduce it. Remove any confidential
data from the workbook first.

This project has a single maintainer: reports are read as soon as possible, without a guaranteed delay.

## In scope

- Reading a workbook received from someone else: it must never run code, write to other files, exhaust the
  memory or hang the program.
- The generated C++: no text from a workbook may become code in it.

## Out of scope

- Attacks that need control of the user's own machine.
- Reports from automated scanners with no demonstrated impact.
