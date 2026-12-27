; The texts of the setup: ไทย
;
; To translate: copy this file, name the copy after the language (de.nsh, pl.nsh ...), put the name NSIS has for the
; language into the two lines below, translate what stands in quotes, and include the file in samp-de.nsi.
; $\r$\n is a new line; what stands in ${...} is filled in when the setup is built, $0 and $GameWin64 while it runs.

!insertmacro MUI_LANGUAGE "Thai"
!define TEXTS_OF ${LANG_THAI}

LangString welcomeTitle ${TEXTS_OF} "ติดตั้ง samp-de ${VERSION}"
LangString welcomeText ${TEXTS_OF} "โปรแกรมนี้จะวาง samp-de ซึ่งเป็นไคลเอนต์ SA-MP สำหรับ ${GAME} ลงในโฟลเดอร์เกม และติดตั้ง open.mp launcher ที่ใช้เข้าเซิร์ฟเวอร์$\r$\n$\r$\nถ้าเปิดเกมเอง (จาก Steam) เกมจะยังเป็นเกมปกติ$\r$\n$\r$\nปิดเกมก่อนทำต่อ แล้วคลิก $\"ต่อไป$\""
LangString secClient ${TEXTS_OF} "ไคลเอนต์ samp-de"
LangString secLauncher ${TEXTS_OF} "open.mp launcher"
LangString descClient ${TEXTS_OF} "ไคลเอนต์ในโฟลเดอร์เกม: version.dll ข้าง SanAndreas.exe"
LangString descLauncher ${TEXTS_OF} "open.mp launcher ที่รองรับ Definitive Edition: รายชื่อเซิร์ฟเวอร์ การเข้าเล่น และการอัปเดตไคลเอนต์"
LangString dirTop ${TEXTS_OF} "เลือกโฟลเดอร์ของ ${GAME} (โฟลเดอร์ที่มี Gameface อยู่) ถ้าเกมอยู่ใน Steam โปรแกรมติดตั้งหาเจอแล้ว"
LangString dirDest ${TEXTS_OF} "โฟลเดอร์เกม"
LangString noGameHere ${TEXTS_OF} "ไม่มีเกมในโฟลเดอร์นี้: ไม่พบ Gameface\Binaries\Win64\SanAndreas.exe$\r$\n$\r$\nเลือกโฟลเดอร์ของ ${GAME}"
LangString unknownBuild ${TEXTS_OF} "เกมเวอร์ชันนี้ยังไม่ได้ทดสอบกับ samp-de ${VERSION} ไคลเอนต์อาจใช้งานไม่ได้ (เช่น หลังเกมอัปเดต)$\r$\n$\r$\nต้องการติดตั้งต่อหรือไม่?"
LangString gameRunning ${TEXTS_OF} "เกมกำลังทำงานอยู่ ปิด ${GAME} แล้วคลิก $\"ลองใหม่$\""
LangString cannotWrite ${TEXTS_OF} "เขียนลงโฟลเดอร์เกมไม่ได้:$\r$\n$GameWin64$\r$\n$\r$\nเปิดโปรแกรมติดตั้งในฐานะผู้ดูแลระบบ"
LangString keptOther ${TEXTS_OF} "ในโฟลเดอร์เกมมี version.dll อื่นอยู่ (ของม็อดอื่น) ไฟล์นั้นถูกเก็บไว้เป็น ${KEPT_DLL} และจะกลับมาเมื่อลบ samp-de"
LangString cannotKeep ${TEXTS_OF} "เก็บ version.dll ของม็อดอื่นไว้ไม่ได้ ไม่มีการเปลี่ยนแปลงใด ๆ"
LangString damagedSetup ${TEXTS_OF} "โปรแกรมติดตั้งนี้เสียหาย: ไคลเอนต์ข้างในไม่ตรงกัน ดาวน์โหลดใหม่อีกครั้ง"
LangString inUse ${TEXTS_OF} "version.dll ในโฟลเดอร์เกมกำลังถูกใช้งาน ปิดเกมและโปรแกรมที่ใช้ไฟล์นี้ แล้วเปิดโปรแกรมติดตั้งอีกครั้ง"
LangString verifyFailed ${TEXTS_OF} "เขียนไคลเอนต์ลงโฟลเดอร์เกมไม่ได้: หลังคัดลอกแล้วไฟล์หายไปหรือไม่ตรงกัน ส่วนใหญ่เกิดจากโปรแกรมป้องกันไวรัส ให้ยกเว้นโฟลเดอร์เกมแล้วเปิดโปรแกรมติดตั้งอีกครั้ง"
LangString launcherFailed ${TEXTS_OF} "ติดตั้ง open.mp launcher ไม่สำเร็จ (รหัส $0) ไคลเอนต์ติดตั้งแล้ว ส่วน launcher ติดตั้งภายหลังได้"
LangString detailGame ${TEXTS_OF} "โฟลเดอร์เกม:"
LangString detailBuild ${TEXTS_OF} "เวอร์ชันเกม:"
LangString buildKnown ${TEXTS_OF} "รู้จัก (Steam)"
LangString buildOther ${TEXTS_OF} "ยังไม่ได้ทดสอบ"
LangString detailKeep ${TEXTS_OF} "เก็บ version.dll ของม็อดอื่นไว้เป็น ${KEPT_DLL}"
LangString detailUpdate ${TEXTS_OF} "กำลังอัปเดตไคลเอนต์ samp-de"
LangString detailVerified ${TEXTS_OF} "เขียนและตรวจสอบไคลเอนต์แล้ว (SHA-256 ตรงกัน)"
LangString detailLauncher ${TEXTS_OF} "กำลังติดตั้ง open.mp launcher..."
LangString detailLauncherDone ${TEXTS_OF} "ติดตั้ง open.mp launcher แล้ว:"
LangString runLauncher ${TEXTS_OF} "เปิด open.mp launcher"
LangString finishText ${TEXTS_OF} "ติดตั้ง samp-de ${VERSION} แล้ว$\r$\n$\r$\nเข้าเซิร์ฟเวอร์จาก open.mp launcher ถ้าในนั้นเลือก GTA แบบเดิมอยู่: Settings → Default game → GTA: San Andreas - The Definitive Edition$\r$\n$\r$\nlauncher จะติดตั้งไคลเอนต์เวอร์ชันใหม่ให้เอง"
LangString needWin10x64 ${TEXTS_OF} "ต้องใช้ Windows 10 หรือ 11 แบบ 64 บิต"
LangString alreadyRunning ${TEXTS_OF} "โปรแกรมติดตั้ง samp-de เปิดอยู่แล้ว"
LangString displayName ${TEXTS_OF} "samp-de (SA-MP for ${GAME})"
LangString unRemoved ${TEXTS_OF} "ลบไคลเอนต์ samp-de ออกจากโฟลเดอร์เกมแล้ว การตั้งค่าและ log (samp-de.ini, samp-de*.log) ยังอยู่"
LangString unRestored ${TEXTS_OF} "version.dll ของม็อดอื่นกลับมาที่เดิมแล้ว"

!undef TEXTS_OF
