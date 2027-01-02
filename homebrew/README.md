# homebrew

The Homebrew formula that installs the macOS release.

- `vertical3d.rb.in` is the formula's template. `scripts/formula.ts` fills in the release's URL and
  checksum, and `scripts/tap.ts` pushes the formula to the tap
  [farrcraft/homebrew-tap](https://github.com/farrcraft/homebrew-tap).

[docs/contributing/Releasing.md](../docs/contributing/Releasing.md#the-homebrew-formula) says what
the formula does, and how it is checked and published.
