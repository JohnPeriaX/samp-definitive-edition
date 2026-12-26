// GTA San Andreas - The Definitive Edition with the samp-de client (a version.dll next to SanAndreas.exe).
//
// The game goes online only when it is started from here: a one-time launch ticket tells the client the server,
// the nickname and the password, as SA-MP's command line did. Started by itself (its exe, Steam) the game stays
// the plain game.

use std::path::{Path, PathBuf};
use std::time::{SystemTime, UNIX_EPOCH};

const GAME_EXE: &str = "SanAndreas.exe";
const CLIENT_DLL: &str = "version.dll";
const CLIENT_VERSION_FILE: &str = "samp-de.version";
// Another mod's version.dll (an ASI loader, say) found in place of the client, kept under this name.
const KEPT_DLL: &str = "version.dll.before-samp-de";
const WIN64: [&str; 3] = ["Gameface", "Binaries", "Win64"];
const GAME_FOLDER: &str = "GTA San Andreas - The Definitive Edition";
const STEAM_APP: u32 = 1547000;
// The text every samp-de client build has in it: a file without it is not the client.
const CLIENT_MARK: &[u8] = b"samp-de client ";

fn is_game_dir(dir: &Path) -> bool {
    dir.join(GAME_EXE).is_file()
}

// The folder with SanAndreas.exe: from the game's own folder, from that folder itself, or from the exe.
fn win64_of(path: &str) -> Option<PathBuf> {
    let given = PathBuf::from(path.trim());
    if given.as_os_str().is_empty() {
        return None;
    }
    let mut candidates = vec![given.clone()];
    if given.is_file() {
        if let Some(parent) = given.parent() {
            candidates.push(parent.to_path_buf());
        }
    }
    let mut deep = given.clone();
    for part in WIN64.iter() {
        deep.push(part);
    }
    candidates.push(deep);
    candidates.into_iter().find(|dir| is_game_dir(dir))
}

// Steam's libraries: its own folder and those in steamapps/libraryfolders.vdf.
#[cfg(target_os = "windows")]
fn steam_libraries() -> Vec<PathBuf> {
    use winreg::enums::HKEY_CURRENT_USER;
    use winreg::RegKey;

    let mut out = Vec::new();
    let steam: Option<String> = RegKey::predef(HKEY_CURRENT_USER)
        .open_subkey("Software\\Valve\\Steam")
        .and_then(|key| key.get_value("SteamPath"))
        .ok();
    if let Some(steam) = steam {
        let root = PathBuf::from(steam.replace('/', "\\"));
        out.push(root.clone());
        let vdf = root.join("steamapps").join("libraryfolders.vdf");
        if let Ok(text) = std::fs::read_to_string(vdf) {
            for line in text.lines() {
                let line = line.trim();
                if !line.starts_with("\"path\"") {
                    continue;
                }
                let value: Vec<&str> = line.split('"').collect();
                if value.len() >= 4 {
                    out.push(PathBuf::from(value[3].replace("\\\\", "\\")));
                }
            }
        }
    }
    out
}

#[cfg(not(target_os = "windows"))]
fn steam_libraries() -> Vec<PathBuf> {
    Vec::new()
}

// Where the game is on this PC: Steam's libraries first, then the usual folders of the other stores.
#[tauri::command]
pub fn find_definitive_path() -> String {
    let mut roots: Vec<PathBuf> = steam_libraries()
        .into_iter()
        .map(|lib| lib.join("steamapps").join("common").join(GAME_FOLDER))
        .collect();
    for base in [
        "C:\\Program Files\\Rockstar Games",
        "C:\\Program Files (x86)\\Rockstar Games",
        "C:\\Program Files\\Epic Games",
        "D:\\Games",
        "C:\\Games",
    ] {
        roots.push(PathBuf::from(base).join(GAME_FOLDER));
        roots.push(PathBuf::from(base).join("GTA San Andreas - Definitive Edition"));
    }
    for root in roots {
        if let Some(found) = win64_of(&root.to_string_lossy()) {
            if found.parent().is_some() {
                return root.to_string_lossy().to_string();
            }
        }
    }
    String::new()
}

// The game's folder as given, checked: the folder with SanAndreas.exe, or an error code for the UI.
#[tauri::command]
pub fn check_definitive_path(path: String) -> Result<String, String> {
    win64_of(&path)
        .map(|dir| dir.to_string_lossy().to_string())
        .ok_or_else(|| "not_found".to_string())
}

// The installed client: its release tag, "unknown" when it is there without one, "" when it is not there.
#[tauri::command]
pub fn definitive_client_version(path: String) -> Result<String, String> {
    let dir = win64_of(&path).ok_or_else(|| "not_found".to_string())?;
    if !dir.join(CLIENT_DLL).is_file() || !has_client_mark(&dir.join(CLIENT_DLL)) {
        return Ok(String::new());
    }
    Ok(std::fs::read_to_string(dir.join(CLIENT_VERSION_FILE))
        .map(|tag| tag.trim().to_string())
        .unwrap_or_else(|_| "unknown".to_string()))
}

fn game_running() -> bool {
    use sysinfo::System;
    let mut system = System::new();
    system.refresh_processes();
    let running = system
        .processes()
        .values()
        .any(|p| p.name().eq_ignore_ascii_case(GAME_EXE));
    running
}

fn has_client_mark(file: &Path) -> bool {
    std::fs::read(file)
        .map(|bytes| bytes.windows(CLIENT_MARK.len()).any(|w| w == CLIENT_MARK))
        .unwrap_or(false)
}

// A 64-bit Windows DLL: "MZ", its PE header, machine x64 (0x8664), the DLL flag.
fn is_x64_dll(bytes: &[u8]) -> bool {
    if bytes.len() < 0x400 || &bytes[0..2] != b"MZ" {
        return false;
    }
    let pe = u32::from_le_bytes([bytes[0x3c], bytes[0x3d], bytes[0x3e], bytes[0x3f]]) as usize;
    if pe + 24 > bytes.len() || &bytes[pe..pe + 4] != b"PE\0\0" {
        return false;
    }
    let machine = u16::from_le_bytes([bytes[pe + 4], bytes[pe + 5]]);
    let characteristics = u16::from_le_bytes([bytes[pe + 22], bytes[pe + 23]]);
    machine == 0x8664 && characteristics & 0x2000 != 0
}

// Puts a downloaded client in place of the installed one, checked before and after: a 64-bit DLL with the
// client's mark, the game not running; the file in place must be the same bytes. The tag goes next to it.
#[tauri::command]
pub fn install_definitive_client(path: String, file: String, tag: String) -> Result<(), String> {
    let dir = win64_of(&path).ok_or_else(|| "not_found".to_string())?;
    let bytes = std::fs::read(&file).map_err(|e| format!("io:{}", e))?;
    if !is_x64_dll(&bytes) || !bytes.windows(CLIENT_MARK.len()).any(|w| w == CLIENT_MARK) {
        let _ = std::fs::remove_file(&file);
        return Err("bad_file".to_string());
    }
    if game_running() {
        return Err("game_running".to_string());
    }
    let target = dir.join(CLIENT_DLL);
    if target.is_file() && !has_client_mark(&target) && !dir.join(KEPT_DLL).exists() {
        std::fs::copy(&target, dir.join(KEPT_DLL)).map_err(|e| access_or_io(e))?;
    }
    let fresh = dir.join(format!("{}.new", CLIENT_DLL));
    std::fs::write(&fresh, &bytes).map_err(|e| access_or_io(e))?;
    if std::fs::read(&fresh).map(|b| b != bytes).unwrap_or(true) {
        let _ = std::fs::remove_file(&fresh);
        return Err("verify_failed".to_string());
    }
    std::fs::rename(&fresh, &target).map_err(|e| {
        let _ = std::fs::remove_file(&fresh);
        access_or_io(e)
    })?;
    if std::fs::read(&target)
        .map(|b| md5::compute(&b) != md5::compute(&bytes))
        .unwrap_or(true)
    {
        return Err("verify_failed".to_string());
    }
    std::fs::write(dir.join(CLIENT_VERSION_FILE), tag.trim()).map_err(|e| access_or_io(e))?;
    let _ = std::fs::remove_file(&file);
    Ok(())
}

/// Runs the launcher's own update, a setup the frontend downloaded and checked: omp-launcher-<version>-setup.exe in a
/// "samp-de" folder. Passive (/P: no questions; it closes this launcher itself) and /R, so that it starts the new
/// launcher when it is done, as Tauri's own updater does. Through ShellExecute, which asks for the rights the setup
/// needs where a plain CreateProcess would fail.
#[tauri::command]
pub async fn run_launcher_update(file: String) -> Result<(), String> {
    let setup = PathBuf::from(&file);
    let name = setup.file_name().and_then(|n| n.to_str()).unwrap_or_default().to_ascii_lowercase();
    let in_ours = setup
        .parent()
        .and_then(|d| d.file_name())
        .map_or(false, |d| d.eq_ignore_ascii_case("samp-de"));
    if !name.starts_with("omp-launcher-") || !name.ends_with("-setup.exe") || !in_ours || !setup.is_file() {
        return Err("not_found".to_string());
    }
    #[cfg(windows)]
    {
        use std::os::windows::ffi::OsStrExt;
        use windows_sys::Win32::UI::Shell::ShellExecuteW;
        use windows_sys::Win32::UI::WindowsAndMessaging::SW_SHOWNORMAL;
        let wide = |s: &std::ffi::OsStr| s.encode_wide().chain(Some(0)).collect::<Vec<u16>>();
        let verb = wide(std::ffi::OsStr::new("open"));
        let path = wide(setup.as_os_str());
        let params = wide(std::ffi::OsStr::new("/P /R"));
        // Above 32: it started. Refused rights come back as an error, and the frontend offers the download instead.
        let started = unsafe {
            ShellExecuteW(0, verb.as_ptr(), path.as_ptr(), params.as_ptr(), std::ptr::null(), SW_SHOWNORMAL)
        };
        if started > 32 {
            Ok(())
        } else {
            Err(format!("io:ShellExecute {}", started))
        }
    }
    #[cfg(not(windows))]
    Err("other".to_string())
}

fn access_or_io(e: std::io::Error) -> String {
    if e.kind() == std::io::ErrorKind::PermissionDenied {
        "need_admin".to_string()
    } else {
        format!("io:{}", e)
    }
}

// %LOCALAPPDATA%\samp-de\launch.ini, UTF-16 with its BOM so that the client reads any nickname as it is.
// release: the one of SA-MP that the server is told, "R5" say; without one the client takes its own setting.
fn write_ticket(
    name: &str,
    ip: &str,
    port: i32,
    password: &str,
    release: &str,
) -> Result<(), String> {
    let base = dirs::data_local_dir().ok_or_else(|| "io:no local app data folder".to_string())?;
    let folder = base.join("samp-de");
    std::fs::create_dir_all(&folder).map_err(|e| format!("io:{}", e))?;
    let clean = |s: &str| s.replace(['\r', '\n'], "");
    let time = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_secs())
        .unwrap_or(0);
    let mut text = format!(
        "[launch]\r\ntime={}\r\nhost={}\r\nport={}\r\nname={}\r\npassword={}\r\n",
        time,
        clean(ip),
        port,
        clean(name),
        clean(password)
    );
    if !release.is_empty() {
        text += &format!("version={}\r\n", clean(release));
    }
    let mut bytes = vec![0xFF, 0xFE];
    for unit in text.encode_utf16() {
        bytes.extend_from_slice(&unit.to_le_bytes());
    }
    std::fs::write(folder.join("launch.ini"), bytes).map_err(|e| format!("io:{}", e))
}

// The Steam copy's app id: its folder is <library>\steamapps\common\<game> with Steam's manifest of it beside.
fn steam_app_of(win64: &Path) -> Option<u32> {
    let root = win64.parent()?.parent()?.parent()?;
    let steamapps = root.parent()?.parent()?;
    steamapps
        .join(format!("appmanifest_{}.acf", STEAM_APP))
        .is_file()
        .then_some(STEAM_APP)
}

// Starts the game for a server, as SA-MP's launcher started gta_sa.exe with -c -h -p -n. The Steam copy is started
// through Steam (it runs the Rockstar Games Launcher, which runs the game): started by its exe, the game has Steam
// start it again with -launchTitleInFolder, and Steam asks the player every time to confirm those parameters.
#[tauri::command]
pub fn run_definitive(
    name: String,
    ip: String,
    port: i32,
    password: String,
    path: String,
    release: String,
) -> Result<(), String> {
    let dir = win64_of(&path).ok_or_else(|| "not_found".to_string())?;
    if !dir.join(CLIENT_DLL).is_file() || !has_client_mark(&dir.join(CLIENT_DLL)) {
        return Err("no_client".to_string());
    }
    if game_running() {
        return Err("game_running".to_string());
    }
    write_ticket(&name, &ip, port, &password, &release)?;
    if let Some(app) = steam_app_of(&dir) {
        return std::process::Command::new("explorer.exe")
            .arg(format!("steam://rungameid/{}", app))
            .spawn()
            .map(|_| ())
            .map_err(|e| access_or_io(e));
    }
    std::process::Command::new(dir.join(GAME_EXE))
        .current_dir(&dir)
        .spawn()
        .map(|_| ())
        .map_err(|e| access_or_io(e))
}

#[cfg(test)]
mod tests {
    use super::*;

    // cargo test -- --ignored --nocapture: where the game is on this PC.
    #[test]
    #[ignore]
    fn finds_the_game_here() {
        let found = find_definitive_path();
        let win64 = check_definitive_path(found.clone());
        println!("found: {:?} -> {:?}", found, win64);
        if let Ok(dir) = win64 {
            println!("steam app: {:?}", steam_app_of(Path::new(&dir)));
        }
    }

    #[test]
    fn a_dll_is_told_from_other_files() {
        let mut dll = vec![0u8; 0x400];
        dll[0] = b'M';
        dll[1] = b'Z';
        dll[0x3c] = 0x80;
        dll[0x80..0x84].copy_from_slice(b"PE\0\0");
        dll[0x84..0x86].copy_from_slice(&0x8664u16.to_le_bytes());
        dll[0x96..0x98].copy_from_slice(&0x2022u16.to_le_bytes());
        assert!(is_x64_dll(&dll));
        dll[0x84..0x86].copy_from_slice(&0x014cu16.to_le_bytes()); // x86
        assert!(!is_x64_dll(&dll));
        assert!(!is_x64_dll(b"<html>not a file</html>"));
    }

    fn fake_client(extra: &[u8]) -> Vec<u8> {
        let mut dll = vec![0u8; 0x400];
        dll[0] = b'M';
        dll[1] = b'Z';
        dll[0x3c] = 0x80;
        dll[0x80..0x84].copy_from_slice(b"PE\0\0");
        dll[0x84..0x86].copy_from_slice(&0x8664u16.to_le_bytes());
        dll[0x96..0x98].copy_from_slice(&0x2022u16.to_le_bytes());
        dll.extend_from_slice(extra);
        dll
    }

    #[test]
    fn the_client_is_installed_checked_and_another_mod_kept() {
        if game_running() {
            eprintln!("skipped: the game is running, and then nothing is installed");
            return;
        }
        let root = std::env::temp_dir()
            .join("samp-de-launcher-install")
            .join(GAME_FOLDER);
        let win64 = root.join("Gameface").join("Binaries").join("Win64");
        let _ = std::fs::remove_dir_all(root.parent().unwrap());
        std::fs::create_dir_all(&win64).unwrap();
        std::fs::write(win64.join(GAME_EXE), b"x").unwrap();
        std::fs::write(win64.join(CLIENT_DLL), b"another mod").unwrap();
        let game = root.to_string_lossy().to_string();
        assert_eq!(definitive_client_version(game.clone()), Ok(String::new()));

        // Not the client: refused, nothing changed.
        let wrong = root.parent().unwrap().join("wrong.download");
        std::fs::write(&wrong, fake_client(b"something else")).unwrap();
        assert_eq!(
            install_definitive_client(
                game.clone(),
                wrong.to_string_lossy().to_string(),
                "v1".into()
            ),
            Err("bad_file".to_string())
        );
        assert_eq!(
            std::fs::read(win64.join(CLIENT_DLL)).unwrap(),
            b"another mod"
        );

        let client = fake_client(b"samp-de client 9.99");
        let file = root.parent().unwrap().join("client.download");
        std::fs::write(&file, &client).unwrap();
        install_definitive_client(
            game.clone(),
            file.to_string_lossy().to_string(),
            "v9.99".into(),
        )
        .unwrap();
        assert_eq!(std::fs::read(win64.join(CLIENT_DLL)).unwrap(), client);
        assert_eq!(std::fs::read(win64.join(KEPT_DLL)).unwrap(), b"another mod");
        assert_eq!(
            definitive_client_version(game.clone()),
            Ok("v9.99".to_string())
        );
        assert!(!file.exists() && !win64.join("version.dll.new").exists());

        // An update replaces the client and leaves the kept file alone.
        let newer = fake_client(b"samp-de client 10.0");
        std::fs::write(&file, &newer).unwrap();
        install_definitive_client(
            game.clone(),
            file.to_string_lossy().to_string(),
            "v10.0".into(),
        )
        .unwrap();
        assert_eq!(std::fs::read(win64.join(CLIENT_DLL)).unwrap(), newer);
        assert_eq!(std::fs::read(win64.join(KEPT_DLL)).unwrap(), b"another mod");
        let _ = std::fs::remove_dir_all(root.parent().unwrap());
    }

    #[test]
    fn the_steam_copy_is_told_by_its_manifest() {
        let library = std::env::temp_dir().join("samp-de-launcher-steam");
        let win64 = library
            .join("steamapps")
            .join("common")
            .join(GAME_FOLDER)
            .join("Gameface")
            .join("Binaries")
            .join("Win64");
        let _ = std::fs::remove_dir_all(&library);
        std::fs::create_dir_all(&win64).unwrap();
        assert_eq!(steam_app_of(&win64), None);
        let manifest = library
            .join("steamapps")
            .join(format!("appmanifest_{}.acf", STEAM_APP));
        std::fs::write(&manifest, b"\"AppState\" {}").unwrap();
        assert_eq!(steam_app_of(&win64), Some(STEAM_APP));
        let _ = std::fs::remove_dir_all(&library);
    }

    #[test]
    fn the_game_folder_is_found_from_its_root_or_its_exe() {
        let root = std::env::temp_dir()
            .join("samp-de-launcher-test")
            .join(GAME_FOLDER);
        let win64 = root.join("Gameface").join("Binaries").join("Win64");
        std::fs::create_dir_all(&win64).unwrap();
        std::fs::write(win64.join(GAME_EXE), b"x").unwrap();
        assert_eq!(win64_of(&root.to_string_lossy()), Some(win64.clone()));
        assert_eq!(win64_of(&win64.to_string_lossy()), Some(win64.clone()));
        assert_eq!(
            win64_of(&win64.join(GAME_EXE).to_string_lossy()),
            Some(win64.clone())
        );
        assert_eq!(win64_of(&root.join("nothing").to_string_lossy()), None);
        let _ = std::fs::remove_dir_all(root.parent().unwrap());
    }
}
