# Contributing

Thanks for helping. These rules keep the client close to SA-MP and the repository easy to work in.

## Reporting a bug

Open an [issue](https://github.com/PainFrenemy2/samp-definitive-edition/issues/new/choose) and give:

- the client version (`samp-de.version` in the game's `Gameface\Binaries\Win64` folder) and the launcher version;
- what you did, what you expected and what happened;
- for a kick or a crash: `samp-de.log` and `samp-de.debug.log` from the same folder, and the crash report if the
  client wrote one. **Take passwords, IP addresses and anything private out first.**

Only the Steam release of the game is supported; reports from pirated copies are closed.

## Changing the code

- The aim is SA-MP's behaviour: what SA-MP 0.3.7 does one way, the client does the same way. Extras are welcome when
  they do not change what servers see.
- Follow the style of the code around your change: C++20, English names and comments, no new warnings.
- Build with `build.bat` (see [Building](README.md#building)) and try the change on a server before you send it.
- Keep a pull request to one change, and say what it changes and why.
- `launcher/` is the open.mp launcher: keep its name, icons and branding as they are (its license requires it).
  Changes there are under its license, MPL 2.0.

By sending a contribution you agree to section 7 of the [license](LICENSE).
