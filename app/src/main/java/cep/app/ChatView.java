package cep.app;

import java.util.HashMap;
import java.util.Map;
import java.util.function.BiConsumer;

import javafx.collections.FXCollections;
import javafx.collections.ObservableList;
import javafx.geometry.Insets;
import javafx.scene.control.Button;
import javafx.scene.control.Label;
import javafx.scene.control.ListCell;
import javafx.scene.control.ListView;
import javafx.scene.control.TextField;
import javafx.scene.layout.BorderPane;
import javafx.scene.layout.HBox;
import javafx.scene.layout.Priority;
import javafx.scene.layout.VBox;

// Left: the group chat and one DM per member.
// Right: the messages of the chat that is open, and a box to type in.
public class ChatView extends BorderPane {

    public static final String GROUP = "group";

    // a chat is named by a key: "group", or the peer id for a DM
    private final ObservableList<String> chats = FXCollections.observableArrayList(GROUP);
    private final Map<String, ObservableList<Message>> messages = new HashMap<>();
    private final Map<String, String> names = new HashMap<>();

    private final ListView<String> chatList = new ListView<>(chats);
    private final ListView<Message> messageList = new ListView<>();
    private final Label title = new Label();
    private final TextField input = new TextField();

    private BiConsumer<String, String> onSend = (chat, text) -> {};

    public ChatView() {
        messages.put(GROUP, FXCollections.observableArrayList());

        // show names instead of keys in the left list
        chatList.setCellFactory(list -> new ListCell<>() {
            @Override
            protected void updateItem(String key, boolean empty) {
                super.updateItem(key, empty);
                setText(empty || key == null ? null : chatName(key));
            }
        });
        chatList.getSelectionModel().selectedItemProperty().addListener((obs, old, key) -> open(key));
        chatList.setPrefWidth(220);

        Label membersLabel = new Label("Chats");
        VBox left = new VBox(6, membersLabel, chatList);
        VBox.setVgrow(chatList, Priority.ALWAYS);
        left.setPadding(new Insets(8));

        title.setStyle("-fx-font-size: 16px; -fx-font-weight: bold;");

        Button send = new Button("Send");
        send.setDefaultButton(true);
        send.setOnAction(e -> send());
        input.setPromptText("Type a message");
        HBox bottom = new HBox(6, input, send);
        HBox.setHgrow(input, Priority.ALWAYS);

        VBox right = new VBox(6, title, messageList, bottom);
        VBox.setVgrow(messageList, Priority.ALWAYS);
        right.setPadding(new Insets(8));

        setLeft(left);
        setCenter(right);
        chatList.getSelectionModel().select(GROUP);
    }

    public void setOnSend(BiConsumer<String, String> handler) {
        onSend = handler;
    }

    public void setName(String id, String name) {
        names.put(id, name);
        chatList.refresh();
    }

    public String nameOf(String id) {
        return names.getOrDefault(id, id);
    }

    public void addPeer(String id, String name) {
        setName(id, name);
        messages.putIfAbsent(id, FXCollections.observableArrayList());
        if (!chats.contains(id))
            chats.add(id);
        addMessage(GROUP, new Message("", "", name + " joined"));
    }

    public void removePeer(String id) {
        if (id.equals(chatList.getSelectionModel().getSelectedItem()))
            chatList.getSelectionModel().select(GROUP);
        chats.remove(id);
        addMessage(GROUP, new Message("", "", nameOf(id) + " left"));
    }

    public void addMessage(String chat, Message m) {
        ObservableList<Message> list = messages.computeIfAbsent(chat, k -> FXCollections.observableArrayList());
        list.add(m);
        if (list == messageList.getItems())
            messageList.scrollTo(list.size() - 1);
    }

    // mark one of our messages as "sent" or "delivered"
    public void setStatus(String messageId, String status) {
        for (ObservableList<Message> list : messages.values())
            for (Message m : list)
                if (m.id.equals(messageId))
                    m.status = status;
        messageList.refresh();
    }

    private String chatName(String key) {
        return key.equals(GROUP) ? "Group chat" : nameOf(key);
    }

    private void open(String key) {
        if (key == null)
            return;
        title.setText(chatName(key));
        messageList.setItems(messages.get(key));
        if (!messageList.getItems().isEmpty())
            messageList.scrollTo(messageList.getItems().size() - 1);
        input.requestFocus();
    }

    private void send() {
        String text = input.getText().trim();
        String key = chatList.getSelectionModel().getSelectedItem();
        if (text.isEmpty() || key == null)
            return;
        onSend.accept(key, text);
        input.clear();
    }
}