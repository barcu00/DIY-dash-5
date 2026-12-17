# Web CONFIG Hardening Implementation Plan

**Goal:** Make Web CONFIG safe across firmware schema changes, prevent partial configuration persistence, harden TF-card writes, and clearly distinguish passive CAN profiles from active diagnostic polling.

**Constraints:** All automated tests and firmware builds run in GitHub Actions. Existing touch-screen save behavior and both 5-inch and 7-inch hardware targets remain unchanged.

## Task 1: Versioned JSON restore

- Add failing native tests for schema 11 layout migration and rejection of future schemas.
- Migrate removed layout index 5 and its bank when reading schema 8-11 JSON.
- Preserve schema-less partial API documents for compatibility.

## Task 2: Transactional Web CONFIG persistence

- Stage and validate the CUSTOM runtime before persistence.
- Check every NVS write result.
- Roll back already-written stores when a later store fails.
- Apply runtime state only after all stores are durable.

## Task 3: TF-card write safety

- Accumulate a complete splash header across partial HTTP receives.
- Replace the splash through temporary and backup names with recovery on rename failure.
- Save JSON backups through a temporary file and atomic rename.

## Task 4: Profile safety and browser reliability

- Expose verification, provenance and active-transmit metadata in the catalog.
- Show EXPERIMENTAL and ACTIVE POLLING warnings before selecting UDS profiles.
- Centralize HTTP error handling and expose failed file operations to the user.

## Task 5: GitHub verification

- Run native tests, script tests, 5-inch build, 7-inch build, simulator and LVGL previews in GitHub Actions.
- Review the complete diff and address Important findings before delivery.
