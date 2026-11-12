# Personal assets

- `fonts/Literata/`: static reading fonts, variable source fonts and their
  [SIL Open Font License](fonts/Literata/Literata-OFL.txt).
- `sleep/`: original tooth artwork variants and the white-background BMP used
  as the reader's custom sleep image.

These files were previously outside the repository in `custom-assets/`.
The firmware does not automatically embed or install these assets. To use them,
copy the desired fonts into `/fonts/Literata/` on the SD card and copy
`sleep/sleep-white-tooth.bmp` to `/sleep.bmp`. Font family choices and the
existing custom sleep-image setting still apply.
