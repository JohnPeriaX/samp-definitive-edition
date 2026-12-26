; The texts of the setup: Bahasa Indonesia
;
; To translate: copy this file, name the copy after the language (de.nsh, pl.nsh ...), put the name NSIS has for the
; language into the two lines below, translate what stands in quotes, and include the file in samp-de.nsi.
; $\r$\n is a new line; what stands in ${...} is filled in when the setup is built, $0 and $GameWin64 while it runs.

!insertmacro MUI_LANGUAGE "Indonesian"
!define TEXTS_OF ${LANG_INDONESIAN}

LangString welcomeTitle ${TEXTS_OF} "Pemasangan samp-de ${VERSION}"
LangString welcomeText ${TEXTS_OF} "Program ini menaruh samp-de, klien SA-MP untuk ${GAME}, di folder game dan memasang open.mp launcher untuk masuk ke server.$\r$\n$\r$\nJika dibuka sendiri (dari Steam), game tetap game biasa.$\r$\n$\r$\nTutup game sebelum melanjutkan, lalu klik $\"Lanjut$\"."
LangString secClient ${TEXTS_OF} "Klien samp-de"
LangString secLauncher ${TEXTS_OF} "open.mp launcher"
LangString descClient ${TEXTS_OF} "Klien di folder game: version.dll di sebelah SanAndreas.exe."
LangString descLauncher ${TEXTS_OF} "open.mp launcher dengan Definitive Edition: daftar server, masuk ke server, pembaruan klien."
LangString dirTop ${TEXTS_OF} "Pilih folder ${GAME} (yang berisi folder Gameface). Jika game ada di Steam, pemasang sudah menemukannya."
LangString dirDest ${TEXTS_OF} "Folder game"
LangString noGameHere ${TEXTS_OF} "Game tidak ada di folder ini: tidak ada Gameface\Binaries\Win64\SanAndreas.exe.$\r$\n$\r$\nPilih folder ${GAME}."
LangString unknownBuild ${TEXTS_OF} "Versi game ini belum dicoba dengan samp-de ${VERSION}: klien mungkin tidak berjalan (misalnya setelah game diperbarui).$\r$\n$\r$\nTetap pasang?"
LangString gameRunning ${TEXTS_OF} "Game sedang berjalan. Tutup ${GAME} lalu klik $\"Coba lagi$\"."
LangString cannotWrite ${TEXTS_OF} "Folder game tidak bisa ditulisi:$\r$\n$GameWin64$\r$\n$\r$\nJalankan pemasang sebagai administrator."
LangString keptOther ${TEXTS_OF} "Di folder game ada version.dll lain (milik mod lain). Berkas itu disimpan sebagai ${KEPT_DLL} dan kembali jika samp-de dihapus."
LangString cannotKeep ${TEXTS_OF} "version.dll milik mod lain tidak bisa disimpan. Tidak ada yang diubah."
LangString damagedSetup ${TEXTS_OF} "Pemasang ini rusak: klien di dalamnya tidak cocok. Unduh lagi."
LangString inUse ${TEXTS_OF} "version.dll di folder game sedang dipakai. Tutup game dan semua yang memakainya, lalu jalankan pemasang lagi."
LangString verifyFailed ${TEXTS_OF} "Klien tidak bisa ditulis ke folder game: setelah disalin, berkasnya hilang atau berbeda. Biasanya diambil antivirus: kecualikan folder game lalu jalankan pemasang lagi."
LangString launcherFailed ${TEXTS_OF} "open.mp launcher tidak terpasang (kode $0). Klien sudah terpasang; launcher bisa dipasang nanti."
LangString detailGame ${TEXTS_OF} "Folder game:"
LangString detailBuild ${TEXTS_OF} "Versi game:"
LangString buildKnown ${TEXTS_OF} "dikenal (Steam)"
LangString buildOther ${TEXTS_OF} "belum dicoba"
LangString detailKeep ${TEXTS_OF} "version.dll milik mod lain disimpan sebagai ${KEPT_DLL}"
LangString detailUpdate ${TEXTS_OF} "Memperbarui klien samp-de"
LangString detailVerified ${TEXTS_OF} "Klien sudah ditulis dan diperiksa (SHA-256 cocok)."
LangString detailLauncher ${TEXTS_OF} "Memasang open.mp launcher..."
LangString detailLauncherDone ${TEXTS_OF} "open.mp launcher terpasang:"
LangString runLauncher ${TEXTS_OF} "Buka open.mp launcher"
LangString finishText ${TEXTS_OF} "samp-de ${VERSION} sudah terpasang.$\r$\n$\r$\nMasuk ke server lewat open.mp launcher. Jika di sana yang dipilih GTA klasik: Pengaturan → Game bawaan → GTA: San Andreas - The Definitive Edition.$\r$\n$\r$\nLauncher memasang versi baru klien dengan sendirinya."
LangString needWin10x64 ${TEXTS_OF} "Diperlukan Windows 10 atau 11 64-bit."
LangString alreadyRunning ${TEXTS_OF} "Pemasang samp-de sudah berjalan."
LangString displayName ${TEXTS_OF} "samp-de (SA-MP untuk ${GAME})"
LangString unRemoved ${TEXTS_OF} "Klien samp-de sudah dihapus dari folder game. Pengaturan dan lognya (samp-de.ini, samp-de*.log) tetap ada."
LangString unRestored ${TEXTS_OF} "version.dll milik mod lain sudah kembali ke tempatnya."

!undef TEXTS_OF
