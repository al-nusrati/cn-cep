package cep.app;

import java.io.File;

import javafx.application.Application;
import javafx.scene.Scene;
import javafx.scene.control.Tab;
import javafx.scene.control.TabPane;
import javafx.stage.FileChooser;
import javafx.stage.Stage;

public class MainApp extends Application {

    private final ChatView chat = new ChatView();
    private final FilesView files = new FilesView();

    @Override
    public void start(Stage stage) {
        Tab chatTab = new Tab("Chat", chat);
        Tab filesTab = new Tab("Files", files);
        TabPane tabs = new TabPane(chatTab, filesTab);
        tabs.setTabClosingPolicy(TabPane.TabClosingPolicy.UNAVAILABLE);

        // for now, our own actions only change the screen
        chat.setOnSend((key, text) -> chat.addMessage(key, new Message("", "me", text)));
        files.setOnShare(() -> {
            File f = new FileChooser().showOpenDialog(stage);
            if (f != null)
                files.addFile(f.getAbsolutePath(), f.getName(), f.length(), "me");
        });
        files.setOnDownload((fileId, name) -> files.setDone(fileId, true));

        addFakeData();

        stage.setTitle("P2P Chat");
        stage.setScene(new Scene(tabs, 900, 600));
        stage.show();
    }

    // sample data so every screen can be checked before the engine exists
    private void addFakeData() {
        chat.addPeer("a1b2c3d4", "ali");
        chat.addPeer("b2c3d4e5", "sara");
        chat.addPeer("c3d4e5f6", "omar");

        chat.addMessage(ChatView.GROUP, new Message("", "ali", "hello everyone"));
        chat.addMessage(ChatView.GROUP, new Message("", "sara", "hi ali"));
        chat.addMessage("b2c3d4e5", new Message("", "sara", "can you send me the notes?"));

        files.addFile("f1", "lecture-notes.pdf", 3_500_000, "sara");
        files.addFile("f2", "project.zip", 12_800_000, "omar");
        files.setProgress("f2", 80, 196, 2);
    }

    public static void main(String[] args) {
        launch(args);
    }
}