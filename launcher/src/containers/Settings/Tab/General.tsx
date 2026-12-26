import { invoke, shell } from "@tauri-apps/api";
import { open } from "@tauri-apps/api/dialog";
import { t } from "i18next";
import { useEffect, useState } from "react";
import { StyleSheet, TextInput, TouchableOpacity, View } from "react-native";
import Text from "../../../components/Text";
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
  const { theme } = useTheme();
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

  return (
    <View
      style={{
        paddingHorizontal: 12,
        overflow: "hidden",
        paddingVertical: 10,
        flex: 1,
      }}
    >
      <Text semibold color={theme.textPrimary} size={2} style={styles.label}>
        {t("settings_game_label")}:
      </Text>
      <View style={styles.pathInputContainer}>
        {(["classic", "definitive"] as const).map((edition) => (
          <TouchableOpacity
            key={edition}
            style={[
              styles.gameButton,
              {
                backgroundColor:
                  game === edition ? theme.primary : `${theme.primary}44`,
                marginLeft: edition === "classic" ? 0 : sc(10),
              },
            ]}
            onPress={() => setGame(edition)}
          >
            <Text semibold color={"#FFFFFF"} size={2}>
              {t(`settings_game_${edition}`)}
            </Text>
          </TouchableOpacity>
        ))}
      </View>
      {game === "definitive" ? (
        <>
          <Text
            semibold
            color={theme.textPrimary}
            size={2}
            style={[styles.label, { marginTop: sc(12) }]}
          >
            {t("settings_definitive_path_input_label")}:
          </Text>
          <View style={styles.pathInputContainer}>
            <TextInput
              value={dePath}
              onChangeText={(text) => setDEPath(text)}
              style={[
                styles.pathInput,
                {
                  color: theme.textPrimary,
                  backgroundColor: theme.textInputBackgroundColor,
                },
              ]}
            />
            <TouchableOpacity
              style={[
                styles.browseButton,
                {
                  backgroundColor: `${theme.primary}BB`,
                  borderColor: theme.textSecondary,
                },
              ]}
              onPress={() => selectDefinitivePath()}
            >
              <Text semibold color={"#FFFFFF"} size={2}>
                {t("browse")}
              </Text>
            </TouchableOpacity>
          </View>
          <Text
            color={`${theme.textPrimary}BB`}
            size={1}
            style={[styles.label, { marginTop: sc(6) }]}
          >
            {deStatus}
          </Text>
          <View style={styles.pathInputContainer}>
            <TouchableOpacity
              style={[
                styles.gameButton,
                { backgroundColor: `${theme.primary}BB` },
              ]}
              onPress={async () => {
                const found = await findDefinitivePath();
                if (found) setDEPath(found);
                else setDEStatus(t("definitive_status_not_found_anywhere"));
              }}
            >
              <Text semibold color={"#FFFFFF"} size={2}>
                {t("settings_definitive_find")}
              </Text>
            </TouchableOpacity>
            <TouchableOpacity
              style={[
                styles.gameButton,
                {
                  backgroundColor: `${theme.primary}BB`,
                  marginLeft: sc(10),
                  opacity: deBusy ? 0.5 : 1,
                },
              ]}
              onPress={() => updateClient()}
            >
              <Text semibold color={"#FFFFFF"} size={2}>
                {t("settings_definitive_update_client")}
              </Text>
            </TouchableOpacity>
          </View>
        </>
      ) : (
        <>
          <Text
            semibold
            color={theme.textPrimary}
            size={2}
            style={[styles.label, { marginTop: sc(12) }]}
          >
            {t("settings_gta_path_input_label")}:
          </Text>
          <View style={styles.pathInputContainer}>
            <TextInput
              value={gtasaPath}
              onChangeText={(text) => setGTASAPath(text)}
              style={[
                styles.pathInput,
                {
                  color: theme.textPrimary,
                  backgroundColor: theme.textInputBackgroundColor,
                },
              ]}
            />
            <TouchableOpacity
              style={[
                styles.browseButton,
                {
                  backgroundColor: `${theme.primary}BB`,
                  borderColor: theme.textSecondary,
                },
              ]}
              onPress={() => selectPath()}
            >
              <Text semibold color={"#FFFFFF"} size={2}>
                {t("browse")}
              </Text>
            </TouchableOpacity>
          </View>
          <TouchableOpacity
            style={[
              styles.importButton,
              {
                backgroundColor: `${theme.primary}BB`,
                borderColor: theme.textSecondary,
              },
            ]}
            onPress={() => importDataFromSAMP()}
          >
            <Text semibold color={"#FFFFFF"} size={2}>
              {t("settings_import_nickname_gta_path_from_samp")}
            </Text>
          </TouchableOpacity>
        </>
      )}
      <TouchableOpacity
        style={[
          styles.importButton,
          {
            backgroundColor: `${theme.primary}BB`,
          },
        ]}
        onPress={() => importFavListFromSAMP()}
      >
        <Text semibold color={"#FFFFFF"} size={2}>
          {t("settings_import_samp_favorite_list")}
        </Text>
      </TouchableOpacity>
      <TouchableOpacity
        style={[
          styles.resetButton,
          {
            backgroundColor: "red",
          },
        ]}
        onPress={() => {
          stateStorage.clear();
          localStorage.clear();
          window.location.reload();
        }}
      >
        <Text semibold color={"#FFFFFF"} size={2}>
          {t("settings_reset_application_data")}
        </Text>
      </TouchableOpacity>
      <View style={styles.appInfoContainer}>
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
  // Where the page is too low, a text gives way first: down to nothing, and nobody sees what a button is for.
  label: {
    flexShrink: 0,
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
  gameButton: {
    height: sc(36),
    paddingHorizontal: sc(15),
    borderRadius: sc(5),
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
