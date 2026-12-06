package cep.app;

import java.io.File;
import java.nio.file.Path;
import java.util.List;

import com.google.gson.JsonElement;
import com.google.gson.JsonObject;

import javafx.application.Application;
import javafx.geometry.Insets;
import javafx.scene.Scene;
import javafx.scene.control.Label;
import javafx.scene.control.Tab;
import javafx.scene.control.TabPane;
import javafx.scene.layout.BorderPane;
import javafx.stage.FileChooser;
import javafx.stage.Stage;

public class MainApp extends Application {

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

        engine = new EngineBridge(fakeEngineCommand(), this::handle);

        stage.setTitle("P2P Chat");
        stage.setScene(new Scene(root, 900, 600));
        stage.show();
    }

    @Override
    public void stop() {
        if (engine != null)
            engine.stop();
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
                status.setText("connected as " + text(e, "name") + " (" + text(e, "my_id") + ")");
            }
            case "peer_joined" -> chat.addPeer(text(e, "id"), text(e, "name"));
            case "peer_left" -> chat.removePeer(text(e, "id"));
            case "message" -> {
                String from = text(e, "from");
                String key = flag(e, "dm") ? from : ChatView.GROUP;
                chat.addMessage(key, new Message("", chat.nameOf(from), text(e, "text")));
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
            case "error" -> status.setText("engine: " + text(e, "text"));
            default -> System.err.println("unknown event: " + e);
        }
    }

    // ---- our actions, sent to the engine as commands ----

    private void sendMessage(String key, String text) {
        String id = "m" + nextMessageId++;
        chat.addMessage(key, new Message(id, "me", text));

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