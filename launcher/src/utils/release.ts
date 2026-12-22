// What the newest release of samp-de has: the client and this launcher, for the automatic updates.
//
// Every release carries a small latest.json with the name, size and SHA-256 of its files, which is a plain download.
// GitHub's API knows the same, but it answers one address 60 times an hour only: behind a provider's shared address, or
// next to another program that asks a lot, it says no for hours. It is asked when a release has no such file.
import { fs, path } from "@tauri-apps/api";
import axios from "axios";
import { download } from "tauri-plugin-upload-api";
import { Log } from "./logger";

const REPOSITORY = "PainFrenemy2/samp-definitive-edition";
const PAGES = `https://github.com/${REPOSITORY}/releases`;
const API = `https://api.github.com/repos/${REPOSITORY}/releases/latest`;
const CLIENT_FILE = "version.dll";
const LAUNCHER_FILE = /^omp-launcher-([0-9A-Za-z.-]+)-setup\.exe$/;
const TAG = /^[0-9A-Za-z.-]+$/;
const TIMEOUT = 10000;
const GOOD_FOR = 60000; // the start and the first server joined ask at about the same time

export interface ReleaseFile {
  version: string; // of the client: the release's tag; of the launcher: the one in the setup's name
  url: string;
  size: number;
  sha256: string; // empty when nobody gives it
}

export interface Release {
  page: string;
  client?: ReleaseFile;
  launcher?: ReleaseFile;
}

interface Listed {
  name?: unknown;
  size?: unknown;
  sha256?: unknown;
}

const releaseOf = (tag: unknown, files: unknown): Release | undefined => {
  if (typeof tag !== "string" || !TAG.test(tag) || !Array.isArray(files))
    return undefined;
  const release: Release = { page: `${PAGES}/tag/${tag}` };
  for (const { name, size, sha256 } of files as Listed[]) {
    if (typeof name !== "string") continue;
    const file = (version: string): ReleaseFile => ({
      version,
      url: `${PAGES}/download/${tag}/${name}`,
      size: typeof size === "number" ? size : 0,
      sha256:
        typeof sha256 === "string" && /^[0-9a-f]{64}$/i.test(sha256)
          ? sha256.toLowerCase()
          : "",
    });
    const launcher = name.match(LAUNCHER_FILE);
    if (name === CLIENT_FILE) release.client = file(tag);
    else if (launcher) release.launcher = file(launcher[1]);
  }
  return release.client || release.launcher ? release : undefined;
};

const fromTheRelease = async () => {
  const folder = await path.join(await path.appLocalDataDir(), "samp-de");
  await fs.createDir(folder, { recursive: true });
  const file = await path.join(folder, "latest.json");
  await Promise.race([
    download(`${PAGES}/latest/download/latest.json`, file),
    new Promise((_, reject) =>
      setTimeout(() => reject(new Error("no answer")), TIMEOUT)
    ),
  ]);
  const { tag, files } = JSON.parse(await fs.readTextFile(file));
  return releaseOf(tag, files);
};

const fromTheApi = async () => {
  const { data } = await axios.get(API, {
    timeout: TIMEOUT,
    headers: { Accept: "application/vnd.github+json" },
  });
  return releaseOf(
    data?.tag_name,
    (data?.assets ?? []).map((asset: any) => ({
      name: asset?.name,
      size: asset?.size,
      sha256: String(asset?.digest ?? "").replace(/^sha256:/, ""),
    }))
  );
};

const ask = async (): Promise<Release | undefined> => {
  for (const from of [fromTheRelease, fromTheApi]) {
    try {
      const release = await from();
      if (release) return release;
    } catch (e) {
      Log.info(
        `samp-de: the newest release is not known from ${
          from === fromTheApi ? "GitHub's API" : "latest.json"
        }: ${e}`
      );
    }
  }
  return undefined;
};

let asked: { at: number; answer: Promise<Release | undefined> } | undefined;

// undefined: GitHub cannot be reached, which the log tells.
export const latestRelease = async (): Promise<Release | undefined> => {
  if (!asked || Date.now() - asked.at > GOOD_FOR)
    asked = { at: Date.now(), answer: ask() };
  const release = await asked.answer;
  if (!release) asked = undefined;
  return release;
};
