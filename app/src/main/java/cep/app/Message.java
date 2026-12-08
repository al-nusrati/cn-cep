package cep.app;

// One line in a chat.
public class Message {
    public final String id;      // our id for messages we send, "" for received ones
    public final String from;    // "" for notices like "ali joined"
    public final String text;
    public final String time;    // "14:05"
    public String status = "";   // "", "sent", "delivered" or "failed"

    public Message(String id, String from, String text, String time) {
        this.id = id;
        this.from = from;
        this.text = text;
        this.time = time;
    }

    @Override
    public String toString() {
        String line = "[" + time + "]  " + (from.isEmpty() ? text : from + ":  " + text);
        if (!status.isEmpty())
            line += "   (" + status + ")";
        return line;
    }
}