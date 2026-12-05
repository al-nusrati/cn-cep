package cep.app;

// One line in a chat.
public class Message {
    public final String id;      // our id for messages we send, "" for received ones
    public final String from;
    public final String text;
    public String status = "";   // "", "sent" or "delivered"

    public Message(String id, String from, String text) {
        this.id = id;
        this.from = from;
        this.text = text;
    }

    @Override
    public String toString() {
        String line = from.isEmpty() ? text : from + ":  " + text;
        if (!status.isEmpty())
            line += "   (" + status + ")";
        return line;
    }
}