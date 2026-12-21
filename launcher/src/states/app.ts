import { OsType } from "@tauri-apps/api/os";
import { create } from "zustand";
import { BUILD_VERSION } from "../constants/app";

// The launcher's own update, from the samp-de releases (see helpers.ts).
export interface OwnUpdate {
  tag: string; // the version in the asset's name, as DEFINITIVE_BUILD
  download: string; // the release's page
  url: string; // the setup
  size: number;
  sha256: string; // empty when GitHub does not give it
}

export interface UpdateInfo {
  version: string;
  download: string;
  changelog: string;
  ompPluginChecksum: string;
  ompPluginDownload: string;
  versions: {
    [version: string]: {
      download: string;
      ompPluginChecksum: string;
      ompPluginDownload: string;
    };
  };
}

interface AppState {
  version: string;
  updateInfo: UpdateInfo | undefined;
  // This build's own newer release (it adds the Definitive Edition), shown instead of the official update.
  ownUpdate: OwnUpdate | undefined;
  setOwnUpdate: (data: OwnUpdate | undefined) => void;
  skippedUpdateVersion: string;
  nativeAppVersion: string;
  hostOS: OsType;
  setUpdateInfo: (data: UpdateInfo) => void;
  setNativeAppVersionValue: (data: string) => void;
  setHostOSValue: (data: OsType) => void;
  skipUpdate: (version: string) => void;
}

const useAppState = create<AppState>()((set) => ({
  version: BUILD_VERSION,
  updateInfo: undefined,
  ownUpdate: undefined,
  setOwnUpdate: (data) => set(() => ({ ownUpdate: data })),
  skippedUpdateVersion: "",
  nativeAppVersion: "",
  hostOS: "" as OsType,
  listType: "favorites",
  setUpdateInfo: (data: UpdateInfo) => set(() => ({ updateInfo: data })),
  setNativeAppVersionValue: (data: string) =>
    set(() => ({ nativeAppVersion: data })),
  setHostOSValue: (data: OsType) => set(() => ({ hostOS: data })),
  skipUpdate: (version) => set(() => ({ skippedUpdateVersion: version })),
}));

export { useAppState };
