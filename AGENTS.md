# CSMOS Agent Instructions

When starting work in this repository, read this file first, then read:

1. `docs/PROJECT_MEMORY.md`
2. `CSMOS.md`
3. `docs/PORTING.md`

Important project direction:

- CSMOS should have its own bootloader.
- GRUB should not be used for the active boot path.
- Limine may remain as an optional compatibility/debug path.
- Keep root `README.md` CSMOS-facing.
- Do not assume imported SMOS docs are present in this repository.
- Preserve user-authored and imported documentation unless asked otherwise.

Before changing bootloader, image, or USB behavior, review
`docs/PROJECT_MEMORY.md` and update it if the decision changes.
