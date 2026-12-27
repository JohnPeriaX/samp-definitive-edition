; The texts of the setup: Türkçe
;
; To translate: copy this file, name the copy after the language (de.nsh, pl.nsh ...), put the name NSIS has for the
; language into the two lines below, translate what stands in quotes, and include the file in samp-de.nsi.
; $\r$\n is a new line; what stands in ${...} is filled in when the setup is built, $0 and $GameWin64 while it runs.

!insertmacro MUI_LANGUAGE "Turkish"
!define TEXTS_OF ${LANG_TURKISH}

LangString welcomeTitle ${TEXTS_OF} "samp-de ${VERSION} kurulumu"
LangString welcomeText ${TEXTS_OF} "Bu program, ${GAME} için SA-MP istemcisi samp-de'yi oyun klasörüne koyar ve sunuculara girmek için open.mp launcher'ı kurar.$\r$\n$\r$\nTek başına (Steam'den) açıldığında oyun normal oyun olarak kalır.$\r$\n$\r$\nDevam etmeden önce oyunu kapat, sonra $\"İleri$\" düğmesine tıkla."
LangString secClient ${TEXTS_OF} "samp-de istemcisi"
LangString secLauncher ${TEXTS_OF} "open.mp launcher"
LangString descClient ${TEXTS_OF} "Oyun klasöründeki istemci: SanAndreas.exe'nin yanındaki version.dll."
LangString descLauncher ${TEXTS_OF} "Definitive Edition destekli open.mp launcher: sunucu listesi, sunucuya girme, istemci güncellemeleri."
LangString dirTop ${TEXTS_OF} "${GAME} klasörünü seç (içinde Gameface klasörü olan). Oyun Steam'deyse kurulum onu zaten buldu."
LangString dirDest ${TEXTS_OF} "Oyun klasörü"
LangString noGameHere ${TEXTS_OF} "Oyun bu klasörde değil: Gameface\Binaries\Win64\SanAndreas.exe yok.$\r$\n$\r$\n${GAME} klasörünü seç."
LangString unknownBuild ${TEXTS_OF} "Oyunun bu sürümü samp-de ${VERSION} ile denenmedi: istemci onunla çalışmayabilir (örneğin bir oyun güncellemesinden sonra).$\r$\n$\r$\nYine de kurulsun mu?"
LangString gameRunning ${TEXTS_OF} "Oyun çalışıyor. ${GAME} oyununu kapat ve $\"Yeniden Dene$\" düğmesine tıkla."
LangString cannotWrite ${TEXTS_OF} "Oyun klasörüne yazılamıyor:$\r$\n$GameWin64$\r$\n$\r$\nKurulumu yönetici olarak çalıştır."
LangString keptOther ${TEXTS_OF} "Oyun klasöründe başka bir version.dll vardı (başka bir modun). ${KEPT_DLL} adıyla saklanır ve samp-de kaldırılınca geri gelir."
LangString cannotKeep ${TEXTS_OF} "Başka bir modun version.dll dosyası saklanamadı. Hiçbir şey değiştirilmedi."
LangString damagedSetup ${TEXTS_OF} "Bu kurulum bozuk: içindeki istemci uyuşmuyor. Yeniden indir."
LangString inUse ${TEXTS_OF} "Oyun klasöründeki version.dll kullanımda. Oyunu ve onu kullanan her şeyi kapat, sonra kurulumu yeniden çalıştır."
LangString verifyFailed ${TEXTS_OF} "İstemci oyun klasörüne yazılamadı: kopyaladıktan sonra dosya yok veya farklı. Çoğu zaman bir antivirüs alır: oyun klasörünü hariç tut ve kurulumu yeniden çalıştır."
LangString launcherFailed ${TEXTS_OF} "open.mp launcher kurulamadı (kod $0). İstemci kuruldu; launcher daha sonra kurulabilir."
LangString detailGame ${TEXTS_OF} "Oyun klasörü:"
LangString detailBuild ${TEXTS_OF} "Oyun sürümü:"
LangString buildKnown ${TEXTS_OF} "bilinen (Steam)"
LangString buildOther ${TEXTS_OF} "denenmedi"
LangString detailKeep ${TEXTS_OF} "Başka bir modun version.dll dosyası ${KEPT_DLL} olarak saklanıyor"
LangString detailUpdate ${TEXTS_OF} "samp-de istemcisi güncelleniyor"
LangString detailVerified ${TEXTS_OF} "İstemci yazıldı ve denetlendi (SHA-256 uyuşuyor)."
LangString detailLauncher ${TEXTS_OF} "open.mp launcher kuruluyor..."
LangString detailLauncherDone ${TEXTS_OF} "open.mp launcher kuruldu:"
LangString runLauncher ${TEXTS_OF} "open.mp launcher'ı başlat"
LangString finishText ${TEXTS_OF} "samp-de ${VERSION} kuruldu.$\r$\n$\r$\nSunuculara open.mp launcher'dan gir. Orada klasik GTA seçiliyse: Ayarlar → Varsayılan oyun → GTA: San Andreas - The Definitive Edition.$\r$\n$\r$\nİstemcinin yeni sürümlerini launcher kendisi kurar."
LangString needWin10x64 ${TEXTS_OF} "64 bit Windows 10 veya 11 gerekli."
LangString alreadyRunning ${TEXTS_OF} "samp-de kurulumu zaten çalışıyor."
LangString displayName ${TEXTS_OF} "samp-de (${GAME} için SA-MP)"
LangString unRemoved ${TEXTS_OF} "samp-de istemcisi oyun klasöründen kaldırıldı. Ayarları ve günlükleri (samp-de.ini, samp-de*.log) kalır."
LangString unRestored ${TEXTS_OF} "Başka bir modun version.dll dosyası yerine geri kondu."

!undef TEXTS_OF
