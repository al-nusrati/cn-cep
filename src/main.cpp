#include <cstdlib>
#include <iostream>
#include <string>
#include "core/engine.hpp"
using namespace std;

// peer --name a --port 5001
// peer --name b --port 5002 --join 127.0.0.1:5001
// Commands come in on stdin, events go out on stdout (one JSON per line).
// See docs/app-engine-protocol.md.

int main(int argc, char* argv[]) {
    string name = "peer";
    int port = 5000;
    string join;

    for (int i = 1; i + 1 < argc; i += 2) {
        string key = argv[i];
        if (key == "--name") name = argv[i + 1];
        else if (key == "--port") port = stoi(argv[i + 1]);
        else if (key == "--join") join = argv[i + 1];
    }

    try {
        Engine engine(name, port);
        if (!join.empty())
            engine.join(join);
        engine.run();
    } catch (const exception& e) {
        cout << Event("error").str("text", e.what()).line() << endl;
        cerr << "error: " << e.what() << endl;
        _Exit(1);
    }

    // The stdin reader thread may still be waiting inside getline().
    // A normal return would wait for it forever, so end the program directly.
    cout << flush;
    _Exit(0);
}