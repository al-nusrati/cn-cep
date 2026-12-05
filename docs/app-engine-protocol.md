# App <-> engine protocol

The app starts `peer.exe` and talks to it through pipes.

- One JSON object per line, UTF-8, each line ends with `\n`.
- App -> engine (stdin): commands, with the key `"cmd"`.
- Engine -> app (stdout): events, with the key `"event"`.
- Engine logs go to stderr, never to stdout.
- Peer ids are 8 hex characters, like `"0a1b2c3d"`.
- `id` in send commands is chosen by the app (like `"m1"`) and comes back in `sent` and `delivered`.

## Commands

| cmd          | fields               | meaning                                 |
| ------------ | -------------------- | --------------------------------------- |
| `send_group` | `id`, `text`         | message to everyone                     |
| `send_dm`    | `id`, `to`, `text`   | message to one peer                     |
| `share_file` | `path`               | share a file from this computer         |
| `download`   | `file_id`, `save_to` | download a shared file                  |
| `quit`       |                      | tell everyone we are leaving, then exit |

Closing the engine's stdin works like `quit`.

## Events

| event           | fields                                                                   | meaning                                                    |
| --------------- | ------------------------------------------------------------------------ | ---------------------------------------------------------- |
| `ready`         | `my_id`, `name`                                                          | engine started; always the first line                      |
| `peer_joined`   | `id`, `name`                                                             | a peer is in the group                                     |
| `peer_left`     | `id`, `reason`                                                           | a peer is gone; reason is `quit` or `no answer`            |
| `message`       | `from`, `dm` (true/false), `text`, `time` (unix seconds)                 | a message arrived                                          |
| `sent`          | `id`                                                                     | our message went out to every receiver                     |
| `delivered`     | `id`                                                                     | every receiver ACKed our message                           |
| `file_added`    | `file_id`, `name`, `size` (bytes), `owner`                               | a file is shared in the group                              |
| `progress`      | `file_id`, `done`, `total` (chunks), `sources` (number of peers sending) | download progress                                          |
| `source_failed` | `file_id`, `peer`                                                        | a peer stopped sending; the download moves to another copy |
| `download_done` | `file_id`, `path`, `verified` (true/false)                               | download finished; verified = SHA-256 matched              |
| `error`         | `text`                                                                   | something went wrong                                       |

## Example

```
-> {"cmd":"send_group","id":"m1","text":"hello"}
<- {"event":"sent","id":"m1"}
<- {"event":"delivered","id":"m1"}
```
