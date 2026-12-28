# Sestriere 2.2.0

Released on 28 December 2026. The changes were tested with a radio simulator that follows
the MeshCore firmware, not with a real radio yet.

## Messages

- **Direct messages are no longer compressed**
  ([#17](https://github.com/atomozero/Sestriere/issues/17),
  [#14](https://github.com/atomozero/Sestriere/issues/14)). Other MeshCore
  apps showed them as garbage, recent firmware dropped them, and some arrived
  cut even between two copies of Sestriere. Messages compressed by older
  versions can still be read.
- **Rooms show who wrote each post**
  ([#13](https://github.com/atomozero/Sestriere/issues/13)). The text started
  with odd characters, which were the key of the author. Posts already saved
  are corrected on the first start, except those of authors whose key has a
  zero in it: their text was never saved.
- **The mark of a delivered message stays.** It went back to waiting after a
  sync, and two messages sent one after the other could swap theirs.
- The list keeps the last message and the unread count after a sync.
- The number of hops is right when a network uses longer hashes: two hops were
  shown as 66.

## Channels

- **Hashtag channels are the same as in the other apps**
  ([#7](https://github.com/atomozero/Sestriere/issues/7)). The key was made
  from the name without the `#`. **Remove the hashtag channels joined with an
  older version, and join them again.**

## Connection, login and contacts

- **Login to repeaters and rooms works again**
  ([#8](https://github.com/atomozero/Sestriere/issues/8),
  [#9](https://github.com/atomozero/Sestriere/issues/9)). The answer of the
  radio was not recognized.
- After a login, a sync no longer changes the selected contact while you write
  to somebody else.
- A contact removed from the radio disappears from the list.
- Connecting while already connected could hang the program.
- Without a radio, Sestriere no longer opens a pseudo terminal by itself.

## Signal, telemetry and paths

- **The telemetry window scrolls**
  ([#18](https://github.com/atomozero/Sestriere/issues/18),
  [#11](https://github.com/atomozero/Sestriere/issues/11)) instead of growing
  past the edge of the screen.
- Telemetry shows the values that the sensors sent; all of them, and with the
  name of the right device.
- The signal of a new contact was made up from its key
  ([#12](https://github.com/atomozero/Sestriere/issues/12)). The time a
  contact was last seen follows its adverts again.
- The signal of your own radio was shown four times too strong.
- A trace over more than one repeater shows all of them, each with its signal.
