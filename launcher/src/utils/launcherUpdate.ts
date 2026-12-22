// The launcher's own update, automatic: the setup of the new version from the samp-de release, checked against the
// SHA-256 GitHub gives for it and run passive (/P: no questions, it closes this launcher) with /R (it starts the new
// one when it is done).
import { fs, invoke, path } from "@tauri-apps/api";
import { t } from "i18next";
import { download } from "tauri-plugin-upload-api";
import { OwnUpdate } from "../states/app";
import { useMessageBox } from "../states/messageModal";
import { Log } from "./logger";

const sha256Hex = async (bytes: Uint8Array) => {
  const digest = await crypto.subtle.digest("SHA-256", bytes);
  return Array.from(new Uint8Array(digest))
    .map((b) => b.toString(16).padStart(2, "0"))
    .join("");
};

// False: it could not be done here (no checksum from GitHub, a failed download, a setup Windows did not start); the
// caller offers the release's page instead.
export const updateLauncher = async (update: OwnUpdate): Promise<boolean> => {
  if (!update.sha256) return false; // a program is run only when GitHub vouches for it
  const { showMessageBox, hideMessageBox } = useMessageBox.getState();
  showMessageBox({
    title: t("launcher_update_title"),
    description: t("launcher_update_progress", { version: update.tag }),
    buttons: [],
  });
  try {
    const dir = await path.join(await path.appLocalDataDir(), "samp-de");
    await fs.createDir(dir, { recursive: true });
    const name = update.tag.replace(/[^0-9A-Za-z.-]/g, "_");
    const file = await path.join(dir, `omp-launcher-${name}-setup.exe`);
    await download(update.url, file);
    const bytes = await fs.readBinaryFile(file);
    if (
      (update.size && bytes.length !== update.size) ||
      (await sha256Hex(bytes)) !== update.sha256
    ) {
      Log.info("The launcher's update does not match its checksum: not run");
      hideMessageBox();
      return false;
    }
    await invoke("run_launcher_update", { file });
    // The setup closes this launcher; should it not get that far, the box goes after a minute.
    setTimeout(hideMessageBox, 60000);
    return true;
  } catch (e) {
    Log.info(`The launcher's update did not work: ${e}`);
    hideMessageBox();
    return false;
  }
};
