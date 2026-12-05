package cep.app;

import java.util.HashMap;
import java.util.Map;
import java.util.function.BiConsumer;

import javafx.geometry.Insets;
import javafx.geometry.Pos;
import javafx.scene.control.Button;
import javafx.scene.control.Label;
import javafx.scene.control.ProgressBar;
import javafx.scene.control.ScrollPane;
import javafx.scene.layout.BorderPane;
import javafx.scene.layout.HBox;
import javafx.scene.layout.Priority;
import javafx.scene.layout.VBox;

// A list of shared files, each with a progress bar and a Download button.
public class FilesView extends BorderPane {

    // the controls of one file row
    private static class Row {
        String name;
        ProgressBar bar = new ProgressBar(0);
        Label status = new Label("");
        Button download = new Button("Download");
    }

    private final VBox rows = new VBox(10);
    private final Map<String, Row> byId = new HashMap<>();

    private Runnable onShare = () -> {};
    private BiConsumer<String, String> onDownload = (fileId, name) -> {};

    public FilesView() {
        Button share = new Button("Share a file...");
        share.setOnAction(e -> onShare.run());
        HBox top = new HBox(share);
        top.setPadding(new Insets(8));

        rows.setPadding(new Insets(8));
        ScrollPane scroll = new ScrollPane(rows);
        scroll.setFitToWidth(true);

        setTop(top);
        setCenter(scroll);
    }

    public void setOnShare(Runnable handler) {
        onShare = handler;
    }

    public void setOnDownload(BiConsumer<String, String> handler) {
        onDownload = handler;
    }

    public void addFile(String fileId, String name, long size, String owner) {
        if (byId.containsKey(fileId))
            return;

        Row row = new Row();
        row.name = name;
        row.bar.setPrefWidth(200);
        row.download.setOnAction(e -> onDownload.accept(fileId, name));

        Label nameLabel = new Label(name);
        nameLabel.setStyle("-fx-font-weight: bold;");
        Label info = new Label(sizeText(size) + ", shared by " + owner);
        VBox text = new VBox(2, nameLabel, info, row.status);
        HBox.setHgrow(text, Priority.ALWAYS);
        text.setMaxWidth(Double.MAX_VALUE);

        HBox line = new HBox(12, text, row.bar, row.download);
        line.setAlignment(Pos.CENTER_LEFT);
        line.setPadding(new Insets(8));
        line.setStyle("-fx-border-color: #cccccc; -fx-border-radius: 4;");

        rows.getChildren().add(line);
        byId.put(fileId, row);
    }

    public void setProgress(String fileId, long done, long total, int sources) {
        Row row = byId.get(fileId);
        if (row == null || total <= 0)
            return;
        row.bar.setProgress((double) done / total);
        row.status.setText(done + " of " + total + " chunks, from " + sources + (sources == 1 ? " peer" : " peers"));
        row.download.setDisable(true);
    }

    public void setStatus(String fileId, String text) {
        Row row = byId.get(fileId);
        if (row != null)
            row.status.setText(text);
    }

    public void setDone(String fileId, boolean verified) {
        Row row = byId.get(fileId);
        if (row == null)
            return;
        row.bar.setProgress(1);
        row.status.setText(verified ? "Downloaded, SHA-256 checked" : "Downloaded, but SHA-256 check FAILED");
        row.download.setDisable(false);
    }

    static String sizeText(long bytes) {
        if (bytes < 1024)
            return bytes + " B";
        if (bytes < 1024 * 1024)
            return String.format("%.1f KiB", bytes / 1024.0);
        return String.format("%.1f MiB", bytes / (1024.0 * 1024.0));
    }
}