// GTA San Andreas - The Definitive Edition with the samp-de client: finding the game, keeping the client up to
// date from its GitHub releases and starting the game for a server.
import { fs, invoke, path } from "@tauri-apps/api";
import axios from "axios";
import { t } from "i18next";
import { download } from "tauri-plugin-upload-api";
import { useJoinServerPrompt } from "../states/joinServerPrompt";
import { useMessageBox } from "../states/messageModal";
import { usePersistentServers, useServers } from "../states/servers";
import { useSettings } from "../states/settings";
import { useSettingsModal } from "../states/settingsModal";
import { getIpAddress } from "./helpers";
import { Log } from "./logger";
import { Server } from "./types";

export const DEFINITIVE_CLIENT_RELEASES =
  "https://api.github.com/repos/PainFrenemy2/samp-definitive-edition/releases/latest";

interface ClientRelease {
  tag: string;
  url: string;
  size: number;
  sha256: string; // empty when GitHub does not give it
}

export const findDefinitivePath = async (): Promise<string> => {
  try {
    return ((await invoke("find_definitive_path")) as string).replace(
      /\\/g,
      "/"
    );
  } catch (e) {
    Log.debug(e);
    return "";
  }
};

// First runs: with no GTA San Andreas set and the Definitive Edition on this PC, the launcher starts that one.
export const pickGameByWhatIsInstalled = async () => {
  const { gameChosen, gtasaPath, dePath } = useSettings.getState();
  if (gameChosen || gtasaPath) return;
  const found =
    dePath && (await isDefinitivePath(dePath))
      ? dePath
      : await findDefinitivePath();
  if (!found) return;
  useSettings.setState({ game: "definitive", dePath: found });
  Log.info(
    "The Definitive Edition is installed and no other game is set: starting that one"
  );
};

export const isDefinitivePath = async (dePath: string): Promise<boolean> =>
  invoke("check_definitive_path", { path: dePath })
    .then(() => true)
    .catch(() => false);

const latestClient = async (): Promise<ClientRelease | undefined> => {
  const { data } = await axios.get(DEFINITIVE_CLIENT_RELEASES, {
    timeout: 10000,
    headers: { Accept: "application/vnd.github+json" },
  });
  const asset = (data?.assets ?? []).find(
    (a: any) => a?.name === "version.dll"
  );
  if (!asset || typeof data.tag_name !== "string") return undefined;
  const digest: string = typeof asset.digest === "string" ? asset.digest : "";
  return {
    tag: data.tag_name,
    url: asset.browser_download_url,
    size: asset.size,
    sha256: digest.startsWith("sha256:") ? digest.slice(7).toLowerCase() : "",
  };
};

const sha256Hex = async (bytes: Uint8Array) => {
  const digest = await crypto.subtle.digest("SHA-256", bytes);
  return Array.from(new Uint8Array(digest))
    .map((b) => b.toString(16).padStart(2, "0"))
    .join("");
};

// Installs the client, or a newer one when GitHub has it. "" = fine (also when GitHub cannot be reached and a
// client is there); otherwise an error code for errorText.
export const updateDefinitiveClient = async (
  dePath: string,
  onProgress?: (done: number, total: number) => void
): Promise<string> => {
  let installed = "";
  try {
    installed = (await invoke("definitive_client_version", {
      path: dePath,
    })) as string;
  } catch (e) {
    return String(e);
  }

  let latest: ClientRelease | undefined;
  try {
    latest = await latestClient();
  } catch (e) {
    Log.debug("samp-de releases:", e);
  }
  if (!latest) return installed ? "" : "no_release";
  if (installed === latest.tag) return "";

  const file = await path.join(
    await path.appLocalDataDir(),
    "samp-de",
    "version.dll.download"
  );
  try {
    await fs.createDir(
      await path.join(await path.appLocalDataDir(), "samp-de"),
      {
        recursive: true,
      }
    );
    await download(latest.url, file, (progress, total) =>
      onProgress?.(progress, total)
    );
    const bytes = await fs.readBinaryFile(file);
    if (latest.size && bytes.length !== latest.size) return "bad_file";
    if (latest.sha256 && (await sha256Hex(bytes)) !== latest.sha256)
      return "bad_file";
  } catch (e) {
    Log.debug("samp-de download:", e);
    return installed ? "" : "download_failed";
  }

  try {
    await invoke("install_definitive_client", {
      path: dePath,
      file,
      tag: latest.tag,
    });
    return "";
  } catch (e) {
    // A client that is there still plays when the game holds the old one or Windows says no.
    return installed && e === "game_running" ? "" : String(e);
  }
};

// At the launcher's start: the client is installed, or updated, for a Definitive Edition that is set, without waiting
// for the first server. Quiet: what fails now is tried again before a server is joined.
export const keepClientUpdated = async () => {
  const { dePath } = useSettings.getState();
  if (!dePath || !(await isDefinitivePath(dePath))) return;
  const result = await updateDefinitiveClient(dePath);
  if (result)
    Log.info(`samp-de client not installed or updated now: ${result}`);
};

export const definitiveErrorText = (code: string) => {
  if (code.startsWith("io:"))
    return t("definitive_error_io", { error: code.slice(3) });
  const known = [
    "not_found",
    "no_client",
    "no_release",
    "download_failed",
    "bad_file",
    "verify_failed",
    "game_running",
    "need_admin",
  ];
  return t(`definitive_error_${known.includes(code) ? code : "other"}`, {
    error: code,
  });
};

export const startDefinitive = async (
  server: Server,
  nickname: string,
  password: string
) => {
  const { addToRecentlyJoined } = usePersistentServers.getState();
  const { showMessageBox, hideMessageBox } = useMessageBox.getState();
  const { show: showSettings } = useSettingsModal.getState();
  const { showPrompt, setServer } = useJoinServerPrompt.getState();
  const { setSelected } = useServers.getState();
  const { dePath } = useSettings.getState();

  const fail = (code: string) =>
    showMessageBox({
      title: t("definitive_error_title"),
      description: definitiveErrorText(code),
      buttons: [
        {
          title: t("open_settings"),
          onPress: () => {
            showPrompt(false);
            showSettings();
            hideMessageBox();
          },
        },
        { title: t("close"), onPress: hideMessageBox },
      ],
    });

  if (!dePath || !(await isDefinitivePath(dePath))) {
    showPrompt(true);
    setServer(server);
    return fail("not_found");
  }

  const updated = await updateDefinitiveClient(dePath);
  if (updated) return fail(updated);

  try {
    await invoke("run_definitive", {
      name: nickname,
      ip: await getIpAddress(server.ip),
      port: server.port,
      password,
      path: dePath,
    });
    addToRecentlyJoined(server);
    setSelected(undefined);
    useSettings.getState().addRecentNickname(nickname);
  } catch (e) {
    fail(String(e));
  }
};
