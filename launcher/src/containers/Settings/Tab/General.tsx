import { invoke, shell } from "@tauri-apps/api";
import { open } from "@tauri-apps/api/dialog";
import { t } from "i18next";
import { useEffect, useState } from "react";
import { StyleSheet, TextInput, TouchableOpacity, View } from "react-native";
import Text from "../../../components/Text";
import { defaultDialogStyles } from "../../../components/defaultDialogStyles";
import { defaultAppearance } from "../../../constants/defaultAppearance";
import { useAppState } from "../../../states/app";
import { usePersistentServers } from "../../../states/servers";
import { useSettings } from "../../../states/settings";
import { useTheme } from "../../../states/theme";
import {
  definitiveErrorText,
  findDefinitivePath,
  isDefinitivePath,
  updateDefinitiveClient,
} from "../../../utils/definitive";
import { checkDirectoryValidity } from "../../../utils/game";
import { Log } from "../../../utils/logger";
import { sc } from "../../../utils/sizeScaler";
import { stateStorage } from "../../../utils/stateStorage";
import { Server } from "../../../utils/types";

const General = () => {
  const { hostOS } = useAppState();
  const { theme, themeType, isLegacy } = useTheme();
  const ui = defaultAppearance[themeType];
  const buttonInk = isLegacy ? "#FFFFFF" : theme.textPrimary;
  const buttonSurface = {
    backgroundColor: isLegacy ? `${theme.primary}BB` : ui.controlFill,
  };
  const {
    gtasaPath,
    setGTASAPath,
    setNickName,
    game,
    setGame,
    dePath,
    setDEPath,
  } = useSettings();
  const { ownUpdate } = useAppState();
  const [deStatus, setDEStatus] = useState("");
  const [deBusy, setDEBusy] = useState(false);

  // The Definitive Edition's folder and its samp-de client, told under the path.
  const describeDefinitive = async (folder: string) => {
    if (!folder) return setDEStatus(t("definitive_status_no_path"));
    if (!(await isDefinitivePath(folder)))
      return setDEStatus(definitiveErrorText("not_found"));
    try {
      const installed: string = await invoke("definitive_client_version", {
        path: folder,
      });
      setDEStatus(
        installed
          ? t("definitive_status_client", { version: installed })
          : t("definitive_status_no_client")
      );
    } catch (e) {
      setDEStatus(definitiveErrorText(String(e)));
    }
  };

  useEffect(() => {
    if (game !== "definitive") return;
    if (dePath) {
      describeDefinitive(dePath);
      return;
    }
    findDefinitivePath().then((found) => {
      if (found) setDEPath(found);
      describeDefinitive(found);
    });
  }, [game, dePath]);

  const selectDefinitivePath = async () => {
    const selected = (await open({
      defaultPath: dePath ? dePath.replace(/\//g, "\\") : undefined,
      directory: true,
    })) as string;
    if (!selected) return;
    const newPath = selected.replace(/\\/g, "/");
    if (await isDefinitivePath(newPath)) setDEPath(newPath);
    else setDEStatus(definitiveErrorText("not_found"));
  };

  const findDefinitive = async () => {
    const found = await findDefinitivePath();
    if (found) setDEPath(found);
    else setDEStatus(t("definitive_status_not_found_anywhere"));
  };

  const updateClient = async () => {
    if (deBusy) return;
    setDEBusy(true);
    setDEStatus(t("definitive_status_updating"));
    const error = await updateDefinitiveClient(dePath, (percent) =>
      setDEStatus(t("definitive_status_downloading", { percent }))
    );
    setDEBusy(false);
    if (error) setDEStatus(definitiveErrorText(error));
    else describeDefinitive(dePath);
  };

  const selectPath = async () => {
    const selected: string = (await open({
      defaultPath:
        hostOS === "Windows_NT" ? gtasaPath.replace(/\//g, "\\") : gtasaPath,
      directory: true,
    })) as string;

    if (selected) {
      const newPath = selected.replace(/\\/g, "/");

      const isDirValid = await checkDirectoryValidity(newPath);
      if (isDirValid) setGTASAPath(newPath);
    }
  };

  const importDataFromSAMP = async () => {
    try {
      const path: string = await invoke("get_gtasa_path_from_samp");
      if (path.length) {
        const newPath = path.replace(/\\/g, "/");
        const isDirValid = await checkDirectoryValidity(newPath);
        if (isDirValid) setGTASAPath(newPath);
      }

      const name: string = await invoke("get_nickname_from_samp");
      if (name.length) {
        setNickName(name);
      }
    } catch (e) {
      Log.debug(e);
    }
  };

  const importFavListFromSAMP = async () => {
    await invoke("get_samp_favorite_list").then((a) => {
      const userData: {
        file_id: string;
        file_version: number;
        server_count: number;
        favorite_servers: {
          ip: string;
          port: number;
          name: string;
          password: string;
          rcon: string;
        }[];
      } = JSON.parse(a as string);

      if (userData.file_id === "SAMP") {
        const { addToFavorites } = usePersistentServers.getState();
        userData.favorite_servers.forEach((server) => {
          const serverInfo: Server = {
            ip: "",
            port: 0,
            hostname: "No information",
            playerCount: 0,
            maxPlayers: 0,
            gameMode: "-",
            language: "-",
            hasPassword: false,
            version: "-",
            usingOmp: false,
            partner: false,
            ping: 0,
            password: "",
            players: [],
            rules: {} as Server["rules"],
          };

          if (server.ip.length) {
            serverInfo.ip = server.ip;
            serverInfo.port = server.port;
            if (server.name.includes("(Retrieving info...)")) {
              serverInfo.hostname += ` (${serverInfo.ip}:${serverInfo.port})`;
            } else {
              serverInfo.hostname = server.name;
            }

            if (server.password.length) {
              serverInfo.password = server.password;
            }

            addToFavorites(serverInfo);
          }
        });
      }
    });
  };

  const definitive = game === "definitive";
  const actions = definitive
    ? [
        { key: "settings_definitive_find", run: findDefinitive },
        { key: "settings_definitive_update_client", run: updateClient },
        {
          key: "settings_import_samp_favorite_list",
          run: importFavListFromSAMP,
        },
      ]
    : [
        {
          key: "settings_import_nickname_gta_path_from_samp",
          run: importDataFromSAMP,
        },
        {
          key: "settings_import_samp_favorite_list",
          run: importFavListFromSAMP,
        },
      ];

  return (
    <View style={isLegacy ? styles.legacyContent : styles.content}>
      <Text
        semibold
        color={theme.textPrimary}
        size={2}
        style={styles.label}
        nativeID="settings-game-label"
      >
        {t("settings_game_label")}:
      </Text>
      <View
        style={[
          styles.games,
          !isLegacy && [styles.gameGroup, { backgroundColor: ui.inputFill }],
        ]}
        role="radiogroup"
        aria-labelledby="settings-game-label"
      >
        {(["classic", "definitive"] as const).map((edition) => {
          const selected = game === edition;
          return (
            <TouchableOpacity
              key={edition}
              role="radio"
              aria-checked={selected}
              style={[
                styles.game,
                isLegacy
                  ? {
                      backgroundColor: selected
                        ? theme.primary
                        : theme.textInputBackgroundColor,
                    }
                  : selected && { backgroundColor: ui.selected },
              ]}
              onPress={() => setGame(edition)}
            >
              <Text
                semibold={isLegacy || selected}
                color={
                  !selected
                    ? theme.textPrimary
                    : isLegacy
                      ? buttonInk
                      : ui.accent
                }
                size={2}
              >
                {t(`settings_game_${edition}`)}
              </Text>
            </TouchableOpacity>
          );
        })}
      </View>
      <Text
        semibold
        color={theme.textPrimary}
        size={2}
        style={[styles.label, styles.pathLabel]}
      >
        {t(
          definitive
            ? "settings_definitive_path_input_label"
            : "settings_gta_path_input_label"
        )}
        :
      </Text>
      <View style={styles.pathInputContainer}>
        <TextInput
          value={definitive ? dePath : gtasaPath}
          onChangeText={(text) =>
            definitive ? setDEPath(text) : setGTASAPath(text)
          }
          style={[
            isLegacy
              ? styles.pathInput
              : [defaultDialogStyles.input, styles.defaultPathInput],
            {
              color: theme.textPrimary,
              backgroundColor: isLegacy
                ? theme.textInputBackgroundColor
                : ui.inputFill,
            },
          ]}
        />
        <TouchableOpacity
          style={[
            isLegacy
              ? styles.browseButton
              : [defaultDialogStyles.button, styles.defaultBrowseButton],
            buttonSurface,
          ]}
          onPress={() => (definitive ? selectDefinitivePath() : selectPath())}
        >
          <Text semibold color={buttonInk} size={2}>
            {t("browse")}
          </Text>
        </TouchableOpacity>
      </View>
      {definitive && (
        <Text
          color={isLegacy ? `${theme.textPrimary}BB` : theme.textSecondary}
          size={1}
          numberOfLines={0}
          role="status"
          style={[styles.label, styles.status]}
        >
          {deStatus}
        </Text>
      )}
      <View
        style={
          isLegacy
            ? undefined
            : [styles.importActions, { backgroundColor: ui.controlFill }]
        }
      >
        {actions.map(({ key, run }, index) => {
          const label = t(key);
          const waits = key === "settings_definitive_update_client" && deBusy;
          return (
            <TouchableOpacity
              key={key}
              disabled={waits}
              style={[
                isLegacy
                  ? [styles.importButton, buttonSurface]
                  : styles.importRow,
                !isLegacy &&
                  index > 0 && { borderTopWidth: 1, borderTopColor: ui.edge },
                waits && { opacity: 0.5 },
              ]}
              accessibilityLabel={isLegacy ? undefined : label}
              onPress={run}
            >
              <Text
                semibold={isLegacy}
                color={buttonInk}
                size={2}
                numberOfLines={isLegacy ? 1 : 0}
                style={isLegacy ? undefined : styles.importLabel}
              >
                {label}
              </Text>
              {!isLegacy && (
                <Text
                  aria-hidden
                  color={ui.accent}
                  style={styles.importChevron}
                >
                  ›
                </Text>
              )}
            </TouchableOpacity>
          );
        })}
      </View>
      <TouchableOpacity
        style={[
          isLegacy
            ? [styles.resetButton, { backgroundColor: "red" }]
            : styles.defaultResetButton,
        ]}
        onPress={() => {
          stateStorage.clear();
          localStorage.clear();
          window.location.reload();
        }}
      >
        <Text
          semibold
          color={isLegacy ? buttonInk : ui.warning}
          size={2}
          numberOfLines={isLegacy ? 1 : 0}
        >
          {t("settings_reset_application_data")}
        </Text>
      </TouchableOpacity>
      <View style={isLegacy ? styles.appInfoContainer : undefined}>
        {ownUpdate && (
          <Text
            style={{ marginBottom: sc(10) }}
            semibold
            size={2}
            onPress={() => shell.open(ownUpdate.download)}
            color={theme.primary}
          >
            {t("settings_new_update_available")}
          </Text>
        )}
      </View>
    </View>
  );
};

const styles = StyleSheet.create({
  content: { paddingHorizontal: 16, paddingTop: 14, paddingBottom: 16 },
  legacyContent: {
    paddingHorizontal: 12,
    paddingVertical: 10,
    overflow: "hidden",
    flex: 1,
  },
  // Where the page is too low, a text gives way first: down to nothing, and nobody sees what a button is for.
  label: { flexShrink: 0 },
  games: { flexDirection: "row", gap: 8, marginTop: 7 },
  gameGroup: { padding: 3, gap: 3, borderRadius: 6 },
  game: {
    flexGrow: 1,
    flexShrink: 1,
    flexBasis: "auto",
    minWidth: 0,
    minHeight: 30,
    paddingHorizontal: 10,
    borderRadius: 5,
    alignItems: "center",
    justifyContent: "center",
  },
  pathLabel: { marginTop: 12 },
  status: { marginTop: 6 },
  defaultPathInput: { flex: 1, minWidth: 0 },
  defaultBrowseButton: { marginLeft: 8 },
  importActions: { marginTop: 14, borderRadius: 6, overflow: "hidden" },
  importRow: {
    minHeight: 36,
    paddingHorizontal: 10,
    paddingVertical: 6,
    gap: 12,
    flexDirection: "row",
    alignItems: "center",
  },
  importLabel: { flex: 1, minWidth: 0 },
  importChevron: { fontSize: 20 },
  defaultResetButton: {
    alignSelf: "flex-end",
    maxWidth: "100%",
    marginTop: 10,
    paddingVertical: 6,
  },
  pathInputContainer: {
    flexDirection: "row",
    alignItems: "center",
    width: "100%",
    marginTop: 7,
  },
  pathInput: {
    paddingHorizontal: sc(10),
    flex: 1,
    height: sc(38),
    borderRadius: sc(5),
    // @ts-ignore
    outlineStyle: "none",
    fontFamily: "Proxima Nova Regular",
    fontSize: sc(17),
  },
  browseButton: {
    height: sc(36),
    paddingHorizontal: sc(15),
    borderRadius: sc(5),
    marginLeft: sc(10),
    justifyContent: "center",
    alignItems: "center",
  },
  importButton: {
    marginTop: sc(8),
    height: sc(36),
    paddingHorizontal: sc(10),
    borderRadius: sc(5),
    justifyContent: "center",
    alignItems: "center",
  },
  resetButton: {
    marginTop: sc(8),
    height: sc(36),
    paddingHorizontal: sc(10),
    borderRadius: sc(5),
    justifyContent: "center",
    alignItems: "center",
  },
  appInfoContainer: {
    flex: 1,
    justifyContent: "flex-end",
    width: "100%",
    alignItems: "center",
  },
});

export default General;
