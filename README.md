```
    ______  _______       __
   /  _/ / / / ___/____  / /___ ___  __      In-Home
   / // /_/ /\__ \/ __ \/ / __ `/ / / /     Streaming
 _/ // __  /___/ / /_/ / / /_/ / /_/ /     Player
/___/_/ /_//____/ .___/_/\__,_/\__, /     For Steam
               /_/            /____/
```

# IHSplay – Joel

An unofficial webOS fork of [mariotaku/IHSplay](https://github.com/mariotaku/ihsplay), an SDL2 client for Steam Remote Play. This fork is developed on [`webos-controller`](https://github.com/Joel-Valentine/ihsplay/tree/webos-controller). The webOS package ID is `com.joel.ihsplay`, so it can be installed alongside upstream IHSplay without replacing it.

## Built on other people's work

The streaming and pairing fixes in this fork were written by others:

- [mariotaku](https://github.com/mariotaku) created IHSplay and IHSlib.
- [Till Voss](https://github.com/tijavo) fixed video and audio stalling after a lost packet, and brought current-Steam pairing to the webOS app.
- [Andre Lima](https://github.com/andreCLima) fixed resent packets blocking the receive window, with a regression test.
- [Simone Caronni](https://github.com/scaronni) wrote the library support for pairing with current Steam ([mariotaku/ihslib#4](https://github.com/mariotaku/ihslib/pull/4)).
- [Cameron Napolitano](https://github.com/cnapolit) maintains the library fork this one builds on, which carries that pairing code and adds other session and controller fixes.

This fork combines that work and adds native DualSense touchpad support, the on-screen keyboard, a controller mouse mode, live stream stats, LG remote Back handling, and verified releases.

## Problems this fork addresses

Try this fork if you use Steam Remote Play (In-Home Streaming) on an LG webOS TV and run into one of these:

- **IHSplay won't pair with the current Steam client.** The fork supports Steam's newer pairing key exchange.
- **The video or audio freezes after lost network packets and doesn't recover.** The fork fixes specific stalls caused by incomplete frames and retransmitted packets. It can't fix a poor network or Bluetooth connection.
- **The DualSense (PS5 controller) touchpad doesn't work in Steam games on the TV.** The fork sends touchpad clicks and finger positions to Steam Input.
- **There's no way to type during a stream.** The fork adds an on-screen keyboard with PlayStation and Xbox controller shortcuts.
- **A launcher or Windows pop-up ignores the controller.** The fork adds a mouse mode that moves the host's pointer with the controller.
- **The picture is soft, or stutters and you can't tell why.** The fork can go past the original 30 Mbps limit, and shows live stream stats.
- **Back on the LG remote doesn't return to the IHSplay dashboard.** The fork makes it end the stream and go back there.

See [Install or build](#install-or-build) to add it through Homebrew Channel.

## What this fork changes

- **Current Steam pairing:** uses the newer pairing key exchange and remembers the negotiated key separately for each host. Pair once from the fork; it does not depend on the stock app's data.
- **Recovery from lost and retransmitted packets:** lets audio and video recover when an incomplete frame blocks a channel, and keeps already-consumed retransmits from obstructing later packets in the receive window. These fixes address specific stalls, not all network or Bluetooth problems.
- **Native DualSense touchpad:** sends the physical click and up to two finger positions to Steam Input as controller data. It does not turn the pad into a mouse or hardcode a game action. Steam Input and the game's layout decide what a press does.
- **LG remote navigation:** Back during a stream ends that stream and returns to the IHSplay dashboard. Keyboard Escape and controller Back keep their own behavior.
- **On-screen keyboard:** Hold the controller button that already opens the streaming menu (Create/Share on the tested DualSense mapping). Select the keyboard icon on the right, then use the D-pad and Cross, or click with the Magic Remote pointer. **Done** or Circle returns to the streaming menu. The keyboard sends ordinary key presses to the focused game or app on the host. The labels are US QWERTY; the host layout determines what each key types.
  - The shortcuts depend on the controller, and the buttons for the one in use appear on the keys they trigger:

    | Action | PlayStation | Xbox-style |
    | --- | --- | --- |
    | Move the highlight | D-pad / left stick | D-pad / left stick |
    | Type the highlighted key | Cross | A |
    | Backspace (hold to repeat) | Square | X |
    | Space (hold to repeat) | Triangle | Y |
    | Move the text cursor (hold to repeat) | L1 / R1 | LB / RB |
    | Shift / Caps Lock | L2 | Left stick click |
    | Letters / symbols | L3 (or R3) | LT |
    | Enter and close | R2 or Options | Menu |
    | Close without Enter | Circle | B |

  - **Shift:** on PlayStation, hold **L2** while typing for capitals, or tap it to turn Caps Lock on or off. On Xbox-style controllers, click the left stick once to capitalize the next letter, again for Caps Lock, and again for lowercase. The on-screen **Shift** key works like the left stick click. It reads **CAPS** while Caps Lock is on.
  - **Touchpad:** slide a finger on a supported touchpad to highlight a key, then click the pad or press Cross to type it. A blue dot shows where your finger is and fills in while the pad is pressed. Touch alone never types, and the touchpad still behaves normally in-game.
  - Closing without Enter leaves already-typed text on the host.
- **Mouse mode:** open the streaming menu and select the mouse icon to move the host's mouse with a controller. The game gets no controller input until you leave.

    | Action | PlayStation | Xbox-style |
    | --- | --- | --- |
    | Move the pointer | Touchpad / left stick | Left stick |
    | Left click (hold to drag) | Touchpad press or Cross | A |
    | Right click | Square | X |
    | Scroll | Right stick up / down | Right stick up / down |
    | Leave mouse mode | Circle | B |

  - The streaming menu still opens while mouse mode is on, so you can click a text box and then open the keyboard to type in it.
- **Bitrate:** select **Bitrate** on the main screen to choose up to 30 (default), 50, 75, or 100 Mbps, or Automatic. It applies from the next stream. If the picture stutters or breaks up, choose a lower one.
- **Smooth video:** select **Smooth video** on the main screen to turn it on or off. It hands each frame over in step with the TV's refreshes and asks the PC for 60 FPS, to remove a stutter that otherwise comes back every 10 to 20 seconds. It adds about one frame (17 ms) of delay, so it is off by default. It was tuned on one webOS 11 TV and adjusts itself to others. If it can't find a steady rhythm, frames are shown as they arrive. It applies from the next stream.
- **Stream stats:** open the streaming menu and select the graph icon. The panel stays in the bottom left while you play.

    | Reading | Where | Meaning |
    | --- | --- | --- |
    | PC gap | PC | Longest wait between two frames the PC made. About 17 ms is normal at 60 FPS. 33 ms or more in a game means the PC was late. |
    | Slowest frame, and the graph | Network | How late frames arrived over the last 10 seconds, compared with the quickest. Blue is good, amber is 10 ms or more, red is 30 ms or more or lost video. Gaps are normal for a still picture. |
    | Ping | Network | Time for a message to reach the PC and be confirmed. |
    | TV decode | TV | Time the TV takes to decode a frame, if it reports one. Some TVs only estimate it. |
    | Delay | Network + TV | Ping plus TV decode. The real delay is higher, because the PC's part isn't included. |
    | Mouse delay | All | Replaces Delay while you move the mouse, if the PC supports it. Time from the movement to its picture, including the PC. Controller input can't be measured this way. |
    | Lost / Repairs | Network | Video that went missing in the last 10 seconds, and times the picture needed a fresh start since you opened the panel. |
    | Target | PC | The bitrate Steam is aiming for. |
    | Last line | PC | How the PC captures and encodes the picture. |

  - With **Smooth video** on, Delay and Mouse delay don't include the time it holds each frame, which is about 17 ms on average.

The fork was tested on an LG webOS TV streaming Satisfactory with a Bluetooth DualSense. The remote Back return and reconnect were verified on-device. The [webOS workflow](https://github.com/Joel-Valentine/ihsplay/actions/workflows/build-test.yml?query=branch%3Awebos-controller) builds an ARM IPK and runs the streaming library's tests. It does not test Steam's per-game layouts or build Raspberry Pi packages on this branch.

## Install or build

In Homebrew Channel, open **Settings → Repositories → Add repository** and enter:

```text
https://raw.githubusercontent.com/Joel-Valentine/ihsplay/homebrew-feed/apps.json
```

Install **IHSplay – Joel**, pair it with the Steam host using the on-screen PIN, and start streaming. The feed points to the exact versioned IPK and its SHA-256. For a manual install, download the `com.joel.ihsplay_…_arm.ipk` from [GitHub Releases](https://github.com/Joel-Valentine/ihsplay/releases) and use your usual webOS developer or Homebrew workflow. Branch builds are available separately as `webos-snapshot` artifacts.

To build locally, clone the branch with recursive submodules and run `./tools/webos/easy_build.sh -DCMAKE_BUILD_TYPE=Release` from the repository root with a webOS ARM SDK and packaging tools installed. Set `TOOLCHAIN_FILE` if your SDK is not in the script's default location. The GitHub workflow runs on every branch push and is the reference for the toolchain and packaging steps.

## Verify a release before installing

From an empty directory, with a recent GitHub CLI and `shasum` installed, set `tag` to the release you want:

```sh
repo=Joel-Valentine/ihsplay
tag=v0.2.23
gh release download "$tag" -R "$repo" -p '*.ipk' -p '*.manifest.json' \
  -p apps.json -p SHA256SUMS -p provenance.jsonl
shasum -a 256 -c SHA256SUMS
gh attestation verify ./*.ipk -R "$repo" --bundle provenance.jsonl \
  --signer-workflow "$repo/.github/workflows/build-test.yml" \
  --source-ref "refs/tags/$tag" --deny-self-hosted-runners
```

The checksum checks the download; the GitHub-signed attestation binds the IPK bytes to the named workflow and source tag. The source commit records the exact `core` and other submodule revisions. CI pins the SDL revision and verifies the SDK and packaging tool downloads by SHA-256. This is build provenance, not a guarantee of byte-for-byte independent rebuilds: the hosted runner image and Ubuntu packages can still change. Homebrew Channel checks the feed's package hash; it does not verify the GitHub attestation.

## Maintainer and agent notes

- `core` pins [Joel-Valentine/ihslib](https://github.com/Joel-Valentine/ihslib/tree/webos-controller). For a library fix, push the core commit first, then update and push the app's submodule pointer so CI can fetch the exact revision.
- A `vX.Y.Z` tag on a tested commit runs the same webOS build and regressions, attests the resulting IPK, then publishes the release and refreshes the Homebrew feed if it is the latest version. Do not tag an old snapshot or upload a separately rebuilt IPK.
- The click and the coordinate reports are separate things to verify. In Steam's controller tester, check that the location moves without a click and that the click registers. Then check the target game. If Steam sees clicks but no position, inspect the capability reply and negotiated report version before trying a game-specific mapping.
- `/app/backend/stream/` owns stream input/lifecycle; the main SDL event loop handles the LG remote's Back key. The native touchpad report and feature handshake live in `core`, not in a launcher or keybinding.
- On the TV, a file named `debug` next to the executable enables `ihsplay.log` on the next launch. Remove the marker when done. Do not publish host key files, logs containing local details, or TV-specific credentials.
- This fork's controller work, TV verification, and documentation were assisted by **Grok Build using GPT-6.2 Sol**. The later keyboard rework (shortcuts, key repeat, appearance, and touchpad dot), mouse mode, stream stats, bitrate setting, CI update, and matching documentation were assisted by **Claude Code using Claude Opus 5.6**. That does not attribute upstream code or every earlier commit to those models; Git history records their authors.

## Credits

See [Built on other people's work](#built-on-other-peoples-work) at the top for the authors of the original project and of the streaming and pairing fixes. The [Steam-Link-PS5 project](https://github.com/jmelovich/steam-link-ps5) provided a reference for the native touchpad report layout and feature-reply behavior. See [LICENSE](LICENSE).
