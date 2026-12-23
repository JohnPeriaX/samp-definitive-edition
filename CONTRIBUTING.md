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

## Translating

Every text of the client stands in one file for each language: `client/lang/<language>.txt`, named as the game names
languages (`de`, `fr`, `pt-BR`, `zh-Hans` ...). The client speaks the language the game is in, and English where there is
no file for it. No programming is needed:

1. Copy [`client/lang/en.txt`](client/lang/en.txt) and translate what stands behind each `=`. The first lines of the
   file say what `{name}`, `{FF8000}` and `\n` mean.
2. Try it: put the file into `samp-de-lang` in the game's `Gameface\Binaries\Win64` folder and choose it with F3,
   Language. The client reads it again whenever you save it, and names mistakes and missing lines in `samp-de.log`.
3. Send it as a pull request, or attach it to an issue. A new file in `client/lang` is built in by itself.

The setup's texts are in `installer/lang`, one `.nsh` file for each language; those of the launcher are in
`launcher/src/locales/translations`.

By sending a contribution you agree to section 7 of the [license](LICENSE).
