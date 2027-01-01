# Rev 13 chat storage and radio review

## Changes

Chat history now uses the SD card under /forge-mesh/chat. Each network and room
has a separate checksummed, versioned archive containing its latest four
messages. Writes are verified before replacing the committed archive. A backup
and a completed temporary archive can be used for recovery. Damaged files are
preserved with a .bad suffix where possible. Existing NVS chat records remain
readable as a fallback. Settings and identities still use NVS.

The previous warning indicated a failed NVS history write. The exact NVS
failure on the user's device has not been established. If the SD card is
missing or unwritable, the message remains in the RAM cache and the UI reports
the failure. RAM history is volatile. This revision does not format the card.

In a room, type directly using the T-Deck keyboard and press Enter or tap Send.
Back returns to the room list. The old Compose step is removed from the room
screen.

## Reference review

WadaMesh's MyMesh::onChannelMessageRecv and queueMessage route messages to
companion clients and the display while connected. Its UI also uses a
segmented filesystem message store with recovery and verification. Forge uses
its own bounded SD snapshots for the current four-message history limit.
The reference implementation is at https://github.com/ALLFATHER-BV/wadamesh.

SquachWatch describes shared-radio scheduling in
https://github.com/skizzophrenic/SquachWatch-CYD. Its T-Deck approach
uses short Meshtastic listening opportunities between MeshCore reception,
taking advantage of the longer Meshtastic preamble. This can reduce gaps
compared with long alternating windows, subject to preamble and timing
assumptions. There is still only one SX1262 radio. Forge's existing switching
is unchanged in this revision. A future scheduler change needs two-network
traffic and timing tests on hardware.

## Device test

Keep the SD card inserted and launch the new image. Connect the MeshCore
companion, send a message and check for the storage warning. Open the same
room, type directly and send. Restart and check that recent messages remain.
Disconnect the companion and verify Meshtastic switching. Use a backed-up SD
card for testing. Hardware operation remains to be verified.
