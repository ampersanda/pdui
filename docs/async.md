# Data that arrives later

pdui rebuilds the tree every frame, so new data shows by itself. What Flutter
does with `FutureBuilder` and `StreamBuilder` takes one struct and one widget
here.

```c
static PduiWidget* build_weather(PduiArena* a, const PduiSnapshot* snapshot, void* userdata) {
    switch (snapshot->state) {
    case PDUI_ASYNC_WAITING:
        return pdui_spinner(a, time);
    case PDUI_ASYNC_ERROR:
        return pdui_text(a, snapshot->error, NULL);
    case PDUI_ASYNC_DATA:
        break;
    }

    return pdui_text(a, snapshot->data, NULL);
}

// In the tree:
pdui_async_builder(a, &weather, build_weather, NULL);
```

## Your own data

Keep a `PduiSnapshot`, and call one of these when a result arrives:

```c
static PduiSnapshot weather; // starts out waiting

pdui_snapshot_set(&weather, data);
pdui_snapshot_fail(&weather, "No Wi-Fi");
```

A future sets the snapshot once, and a stream sets the snapshot many times. The
snapshot keeps the pointers only, so the data and the message must live on.

## HTTP

```c
static PduiFetch weather = { .purpose = "to show the weather", .max_size = 4096 };

// Once, for example when a page opens or a button is pressed:
pdui_fetch(&weather, "example.com", "/today.json");

// In the tree:
pdui_async_builder(a, &weather.snapshot, build_weather, NULL);
```

- The Playdate asks the player for permission the first time.
- The response is in `weather.snapshot.data` as a string, and `weather.size` has
  the length.
- Expect about 4 seconds for a request, and up to 10 more when Wi-Fi was off. Wait
  for the result before refreshing, because a new call cancels the old one.
- To refresh, call `pdui_fetch` again. The old data stays until the new data
  arrives.
- `pdui_fetch_free` stops the request and frees the data.
- Only HTTPS GET requests are covered. For anything else, call
  `pd->network->http` and set a snapshot from the callbacks.

## Permissions

`pdui_fetch` asks by itself. To ask earlier, or for the microphone:

```c
static PduiPermission network;

pdui_request_network(&network, "example.com", "to show the weather");
// `network` goes from PDUI_PERMISSION_ASKING to PDUI_PERMISSION_GRANTED or
// PDUI_PERMISSION_DENIED.
```

The Playdate remembers the answer.
