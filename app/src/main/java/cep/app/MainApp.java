package cep.app;

import java.io.File;
import java.nio.file.Files;
import java.nio.file.Path;
import java.time.Instant;
import java.time.ZoneId;
import java.time.format.DateTimeFormatter;
import java.util.ArrayList;
import java.util.List;
import java.util.Optional;

import com.google.gson.JsonElement;
import com.google.gson.JsonObject;

import javafx.application.Application;
import javafx.application.Platform;
import javafx.geometry.Insets;
import javafx.scene.Scene;
import javafx.scene.control.Alert;
import javafx.scene.control.ButtonType;
import javafx.scene.control.CheckBox;
import javafx.scene.control.Dialog;
import javafx.scene.control.Label;
import javafx.scene.control.Tab;
import javafx.scene.control.TabPane;
import javafx.scene.control.TextField;
import javafx.scene.layout.BorderPane;
import javafx.scene.layout.GridPane;
import javafx.stage.FileChooser;
import javafx.stage.Stage;

public class MainApp extends Application {

    // what the user typed in the start dialog
    record Settings(String name, int port, String join, boolean fake) {}

    private final ChatView chat = new ChatView();
    private final FilesView files = new FilesView();
    private final Label status = new Label("starting engine...");
    private EngineBridge engine;
    private int nextMessageId = 1;

    @Override
    public void start(Stage stage) throws Exception {
        Tab chatTab = new Tab("Chat", chat);
        Tab filesTab = new Tab("Files", files);
        TabPane tabs = new TabPane(chatTab, filesTab);
        tabs.setTabClosingPolicy(TabPane.TabClosingPolicy.UNAVAILABLE);

        BorderPane root = new BorderPane(tabs);
        root.setBottom(status);
        BorderPane.setMargin(status, new Insets(4, 8, 4, 8));

        chat.setOnSend(this::sendMessage);
        files.setOnShare(() -> shareFile(stage));
        files.setOnDownload((fileId, name) -> download(stage, fileId, name));

        Settings settings = askSettings();
        if (settings == null) {   // Cancel
            Platform.exit();
            return;
        }
        try {
            engine = new EngineBridge(engineCommand(settings), this::handle);
        } catch (Exception e) {
            new Alert(Alert.AlertType.ERROR, e.getMessage()).showAndWait();
            Platform.exit();
            return;
        }

        stage.setTitle("P2P Chat - " + settings.name());
        stage.setScene(new Scene(root, 900, 600));
        stage.show();
    }

    @Override
    public void stop() {
        if (engine != null)
            engine.stop();
    }

    // ---- start: who are we, and which engine do we run ----

    private Settings askSettings() {
        TextField name = new TextField(System.getProperty("user.name"));
        TextField port = new TextField("5001");
        TextField join = new TextField();
        join.setPromptText("e.g. 127.0.0.1:5001 (empty for the first peer)");
        CheckBox fake = new CheckBox("Use the fake engine (testing without peer.exe)");

        GridPane grid = new GridPane();
        grid.setHgap(8);
        grid.setVgap(8);
        grid.addRow(0, new Label("Your name"), name);
        grid.addRow(1, new Label("Your port"), port);
        grid.addRow(2, new Label("Join through"), join);
        grid.add(fake, 1, 3);
        join.setPrefColumnCount(26);

        Dialog<ButtonType> dialog = new Dialog<>();
        dialog.setTitle("P2P Chat");
        dialog.setHeaderText("Join the group");
        dialog.getDialogPane().setContent(grid);
        dialog.getDialogPane().getButtonTypes().addAll(ButtonType.OK, ButtonType.CANCEL);

        while (true) {
            Optional<ButtonType> answer = dialog.showAndWait();
            if (answer.isEmpty() || answer.get() != ButtonType.OK)
                return null;

            int p;
            try {
                p = Integer.parseInt(port.getText().trim());
            } catch (NumberFormatException e) {
                p = -1;
            }
            String n = name.getText().trim();
            if (n.isEmpty() || p < 1 || p > 65535) {
                new Alert(Alert.AlertType.WARNING, "Type a name and a port from 1 to 65535.").showAndWait();
                continue;
            }
            return new Settings(n, p, join.getText().trim(), fake.isSelected());
        }
    }

    // peer.exe --name <name> --port <port> [--join <ip:port>]
    private List<String> engineCommand(Settings s) throws Exception {
        if (s.fake())
            return fakeEngineCommand();

        List<String> cmd = new ArrayList<>();
        cmd.add(findEngine().toString());
        cmd.add("--name");
        cmd.add(s.name());
        cmd.add("--port");
        cmd.add(String.valueOf(s.port()));
        if (!s.join().isEmpty()) {
            cmd.add("--join");
            cmd.add(s.join());
        }
        return cmd;
    }

    // the app runs from cn-cep/app, the engine is built into cn-cep/build
    private Path findEngine() throws Exception {
        Path here = Path.of("").toAbsolutePath();
        for (String name : List.of("peer.exe", "peer")) {
            Path p = here.resolve("..").resolve("build").resolve(name).normalize();
            if (Files.exists(p))
                return p;
        }
        throw new Exception("Engine not found in " + here.resolve("..").resolve("build").normalize()
                + ". Build it first: cmake --build build");
    }

    // java -cp <our classes> cep.app.FakeEngine
    private List<String> fakeEngineCommand() throws Exception {
        String java = Path.of(System.getProperty("java.home"), "bin", "java").toString();
        String classes = Path.of(FakeEngine.class.getProtectionDomain().getCodeSource().getLocation().toURI()).toString();
        return List.of(java, "-cp", classes, "cep.app.FakeEngine");
    }

    // ---- events from the engine (always on the JavaFX thread) ----

    private void handle(JsonObject e) {
        switch (text(e, "event")) {
            case "ready" -> {
                chat.setName(text(e, "my_id"), "me");
                chat.setReady(true);
                showStatus("connected as " + text(e, "name") + " (" + text(e, "my_id") + ")", false);
            }
            case "peer_joined" -> chat.addPeer(text(e, "id"), text(e, "name"));
            case "peer_left" -> chat.removePeer(text(e, "id"), text(e, "reason"));
            case "message" -> {
                String from = text(e, "from");
                String key = flag(e, "dm") ? from : ChatView.GROUP;
                chat.addMessage(key, new Message("", chat.nameOf(from), text(e, "text"), clock(number(e, "time"))));
            }
            case "sent" -> chat.setStatus(text(e, "id"), "sent");
            case "delivered" -> chat.setStatus(text(e, "id"), "delivered");
            case "file_added" -> files.addFile(text(e, "file_id"), text(e, "name"),
                    number(e, "size"), chat.nameOf(text(e, "owner")));
            case "progress" -> files.setProgress(text(e, "file_id"), number(e, "done"),
                    number(e, "total"), (int) number(e, "sources"));
            case "source_failed" -> files.setStatus(text(e, "file_id"),
                    chat.nameOf(text(e, "peer")) + " stopped, switching to another copy");
            case "download_done" -> files.setDone(text(e, "file_id"), flag(e, "verified"));
            case "error" -> {
                String t = text(e, "text");
                if (t.startsWith("message ") && t.endsWith(" did not reach everyone"))
                    chat.setStatus(t.split(" ")[1], "failed");
                if (t.equals("engine stopped")) {
                    chat.setReady(false);
                    // keep the first error visible when the engine then stops
                    if (status.getText().startsWith("engine: ")) {
                        showStatus(status.getText() + "  |  engine stopped", true);
                        return;
                    }
                }
                showStatus("engine: " + t, true);
            }
            default -> System.err.println("unknown event: " + e);
        }
    }

    // ---- our actions, sent to the engine as commands ----

    private void sendMessage(String key, String text) {
        String id = "m" + nextMessageId++;
        chat.addMessage(key, new Message(id, "me", text, ChatView.timeNow()));

        JsonObject c = new JsonObject();
        if (key.equals(ChatView.GROUP)) {
            c.addProperty("cmd", "send_group");
        } else {
            c.addProperty("cmd", "send_dm");
            c.addProperty("to", key);
        }
        c.addProperty("id", id);
        c.addProperty("text", text);
        engine.send(c);
    }

    private void shareFile(Stage stage) {
        File f = new FileChooser().showOpenDialog(stage);
        if (f == null)
            return;
        JsonObject c = new JsonObject();
        c.addProperty("cmd", "share_file");
        c.addProperty("path", f.getAbsolutePath());
        engine.send(c);
    }

    private void download(Stage stage, String fileId, String name) {
        FileChooser chooser = new FileChooser();
        chooser.setInitialFileName(name);
        File f = chooser.showSaveDialog(stage);
        if (f == null)
            return;
        files.setStatus(fileId, "starting...");
        JsonObject c = new JsonObject();
        c.addProperty("cmd", "download");
        c.addProperty("file_id", fileId);
        c.addProperty("save_to", f.getAbsolutePath());
        engine.send(c);
    }

    // errors in red, everything else in the normal colour
    private void showStatus(String text, boolean error) {
        status.setText(text);
        status.setStyle(error ? "-fx-text-fill: #c62828;" : "");
    }

    // unix seconds from the engine -> "14:05" on this computer
    private static String clock(long unixSeconds) {
        if (unixSeconds <= 0)
            return ChatView.timeNow();
        return Instant.ofEpochSecond(unixSeconds).atZone(ZoneId.systemDefault())
                .format(DateTimeFormatter.ofPattern("HH:mm"));
    }

    // ---- small helpers: a missing field gives "", 0 or false instead of a crash ----

    private static String text(JsonObject e, String name) {
        JsonElement v = e.get(name);
        return v == null || v.isJsonNull() ? "" : v.getAsString();
    }

    private static long number(JsonObject e, String name) {
        JsonElement v = e.get(name);
        return v == null || v.isJsonNull() ? 0 : v.getAsLong();
    }

    private static boolean flag(JsonObject e, String name) {
        JsonElement v = e.get(name);
        return v != null && !v.isJsonNull() && v.getAsBoolean();
    }

    public static void main(String[] args) {
        launch(args);
    }
}