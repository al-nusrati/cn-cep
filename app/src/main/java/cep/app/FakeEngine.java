package cep.app;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileDescriptor;
import java.io.FileOutputStream;
import java.io.InputStreamReader;
import java.io.PrintStream;
import java.nio.charset.StandardCharsets;

// A pretend engine, so the app can be built before peer.exe is ready.
// Like the real engine, it reads one JSON command per line on stdin
// and prints one JSON event per line on stdout.
public class FakeEngine {

    static final String ME = "0000aaaa";
    static final PrintStream out = new PrintStream(new FileOutputStream(FileDescriptor.out), true, StandardCharsets.UTF_8);
    static int nextFile = 1;

    public static void main(String[] args) throws Exception {
        say("{\"event\":\"ready\",\"my_id\":\"" + ME + "\",\"name\":\"me\"}");
        pause(300);
        say("{\"event\":\"peer_joined\",\"id\":\"a1b2c3d4\",\"name\":\"ali\"}");
        say("{\"event\":\"peer_joined\",\"id\":\"b2c3d4e5\",\"name\":\"sara\"}");
        say("{\"event\":\"peer_joined\",\"id\":\"c3d4e5f6\",\"name\":\"omar\"}");
        pause(300);
        say("{\"event\":\"message\",\"from\":\"a1b2c3d4\",\"dm\":false,\"text\":\"hello everyone\",\"time\":" + now() + "}");
        say("{\"event\":\"file_added\",\"file_id\":\"f0\",\"name\":\"lecture-notes.pdf\",\"size\":3500000,\"owner\":\"b2c3d4e5\"}");

        BufferedReader in = new BufferedReader(new InputStreamReader(System.in, StandardCharsets.UTF_8));
        String line;
        while ((line = in.readLine()) != null) {
            String cmd = field(line, "cmd");

            if (cmd.equals("quit")) {
                break;
            } else if (cmd.equals("send_group") || cmd.equals("send_dm")) {
                String id = field(line, "id");
                pause(200);
                say("{\"event\":\"sent\",\"id\":\"" + id + "\"}");
                pause(500);
                say("{\"event\":\"delivered\",\"id\":\"" + id + "\"}");
                if (cmd.equals("send_dm")) {
                    String to = field(line, "to");
                    pause(800);
                    say("{\"event\":\"message\",\"from\":\"" + to + "\",\"dm\":true,\"text\":\"got it, thanks\",\"time\":" + now() + "}");
                }
            } else if (cmd.equals("share_file")) {
                File f = new File(field(line, "path"));
                say("{\"event\":\"file_added\",\"file_id\":\"f" + nextFile++ + "\",\"name\":" + quote(f.getName())
                        + ",\"size\":" + f.length() + ",\"owner\":\"" + ME + "\"}");
            } else if (cmd.equals("download")) {
                String id = field(line, "file_id");
                String saveTo = field(line, "save_to");
                int total = 20;
                for (int done = 0; done <= total; done++) {
                    int sources = done < 10 ? 2 : 1;
                    if (done == 10)
                        say("{\"event\":\"source_failed\",\"file_id\":\"" + id + "\",\"peer\":\"b2c3d4e5\"}");
                    say("{\"event\":\"progress\",\"file_id\":\"" + id + "\",\"done\":" + done
                            + ",\"total\":" + total + ",\"sources\":" + sources + "}");
                    pause(150);
                }
                say("{\"event\":\"download_done\",\"file_id\":\"" + id + "\",\"path\":" + quote(saveTo) + ",\"verified\":true}");
            } else {
                say("{\"event\":\"error\",\"text\":" + quote("unknown command: " + cmd) + "}");
            }
        }
    }

    static void say(String json) {
        out.println(json);
    }

    static void pause(int ms) throws InterruptedException {
        Thread.sleep(ms);
    }

    static long now() {
        return System.currentTimeMillis() / 1000;
    }

    // make a JSON string: wrap in quotes, escape \ and "
    static String quote(String s) {
        return "\"" + s.replace("\\", "\\\\").replace("\"", "\\\"") + "\"";
    }

    // read the string value of "name":"..." from one JSON line
    static String field(String json, String name) {
        String key = "\"" + name + "\":\"";
        int i = json.indexOf(key);
        if (i < 0)
            return "";
        StringBuilder value = new StringBuilder();
        for (i += key.length(); i < json.length(); i++) {
            char c = json.charAt(i);
            if (c == '"')
                break;
            if (c == '\\' && i + 1 < json.length()) {
                char next = json.charAt(++i);
                switch (next) {
                    case 'n' -> value.append('\n');
                    case 't' -> value.append('\t');
                    case 'r' -> value.append('\r');
                    case 'u' -> {
                        value.append((char) Integer.parseInt(json.substring(i + 1, i + 5), 16));
                        i += 4;
                    }
                    default -> value.append(next);   // \" \\ \/
                }
            } else {
                value.append(c);
            }
        }
        return value.toString();
    }
}