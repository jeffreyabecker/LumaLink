# Distributed Display Protocol (DDP)

Vendored Markdown transcription of the upstream page at <http://www.3waylabs.com/ddp/>.

- Source URL: <http://www.3waylabs.com/ddp/>
- Upstream page title: `Distributed Display Protocol (DDP)`
- Upstream last update noted on page: `2022-09-05`
- Retrieved and converted to Markdown: `2026-03-13`

## Auditability And Editorial Conventions

This file is a **derived vendor document**, not a byte-for-byte mirror of the upstream HTML page.

Use the following review rules when vetting protocol details:

- **Direct transcription** means the content was copied from the upstream page with only Markdown line-wrapping and layout cleanup.
- **Normalized formatting** means the underlying upstream content was preserved, but lists, tables, code blocks, punctuation, or whitespace were repaired so the content is readable in Markdown.
- **Editorial summary** means the content is a faithful summary or paraphrase of the upstream page and should not be treated as exact protocol wording.
- **Editor-added** means the content was added in this repository and does not appear as such in the upstream source.

For wire-level review, implementation work, ABI compatibility, or any normative interpretation, treat **Direct transcription** as the closest local proxy and independently re-check any section marked **Editorial summary** or **Editor-added** against the upstream page.

## Provenance Map

| Section | Provenance | Notes |
| --- | --- | --- |
| Document header and source bullets | Editor-added | Added locally to record source URL, retrieval date, and upstream update date. |
| Auditability And Editorial Conventions | Editor-added | Added locally to make editorial changes explicit for protocol review. |
| Provenance Map | Editor-added | Added locally to identify where the vendored copy differs from the upstream page. |
| Introduction | Editorial summary | Content follows upstream meaning, but wording is not guaranteed verbatim. |
| History | Editorial summary | Bullet list and framing prose are normalized summaries of upstream text. |
| Efficiency | Editorial summary + normalized formatting | Table values come from upstream; surrounding prose is summarized; the quoted Cisco discussion is shortened. |
| DDP Design Philosophy | Editorial summary | Section is summarized from upstream prose. |
| Definitions Used In This Document | Direct transcription + normalized formatting | Definitions are effectively direct, with Markdown bullet formatting cleanup. |
| Protocol Operation | Editorial summary | Behavioral description is summarized from upstream prose. |
| Push Flag | Editorial summary | Derived from upstream subsection text. |
| Timecode | Editorial summary | Derived from upstream subsection text. |
| Source And Destination IDs | Editorial summary | Upstream examples are summarized. |
| Status, Configuration And Management | Editorial summary | Summary only; not a verbatim copy. |
| Port Numbers | Close transcription | Minor formatting cleanup only. |
| Packet Format | Normalized formatting | Flag layout, type fields, IDs, and field widths come from upstream; bullets and labels were reformatted for Markdown readability. |
| To Write To An ID | Close transcription | Wording is very close to upstream with minor cleanup. |
| To Read From An ID | Editorial summary | Upstream behavior preserved, but the sequence is rewritten as a numbered list. |
| Discovery | Editorial summary + normalized formatting | Upstream examples preserved; surrounding prose and list structure normalized. |
| Displaying Data From Local Storage | Close transcription | Minor wording cleanup only. |
| Timecode Usage | Editorial summary | Numeric values are from upstream; explanatory prose is summarized. |
| DMX Legacy Mode | Editorial summary | Numeric and ID details are from upstream; prose is normalized. |
| Data Types | Editor-added synthesis | Upstream page listed this section in navigation, but the retrieved body content was incomplete; this section was synthesized from the Packet Format data type definitions. |
| Configuration, Status And Control | Editorial summary + normalized formatting | JSON keys and example values are from upstream; prose and formatting were normalized. |
| Security | Close transcription | Meaning preserved with minor wording cleanup. |
| Open Protocol | Close transcription | Meaning preserved with minor wording cleanup. |
| References | Normalized formatting | Reference targets are from upstream; list formatting was normalized. |
| Comments | Close transcription | Upstream wording preserved with minor cleanup. |
| Sample Code | Normalized formatting + minor editorial repair | Code blocks were reconstructed from noisy HTML extraction, whitespace was normalized, and identifiers were regularized for legibility. Validate against upstream HTML before treating as canonical sample code. |

## Explicit Local Changes From Upstream

The following changes were introduced in this vendored copy and should be treated as local editorial work rather than upstream protocol text:

- Added the provenance header, auditability rules, and provenance map in this file.
- Reflowed prose into Markdown paragraphs and lists.
- Rebuilt the efficiency comparison as a Markdown table.
- Pretty-printed JSON examples that were inline or irregularly spaced on the source page.
- Reconstructed the sample code blocks from extracted HTML text with normalized indentation and spacing.
- Added the `Data Types` section as a synthesis from the packet format details because the retrieved upstream body did not expose a distinct standalone section body.
- Shortened the Wi-Fi multicast discussion to a concise quote summary instead of reproducing the entire cited passage.

## Introduction

DDP was designed for sending real-time data to distributed lighting displays where synchronization may be important. It can also be used to control other types of devices needing a similar protocol.

DDP is being used today, but some of the advanced features have not yet been decided on. Items in the original document may be presented as tentative or not yet standardized.

## History

Traditionally, the DMX protocol over RS-485 was used to control small numbers of dimmable lights. Because of the relation of DMX to lighting, people have tried to apply DMX to controlling much larger arrays of lights, for example RGB LED displays. However, DMX has many limitations including small universe or data-packet sizes, low update rates, and no methods for display synchronization.

Two popular open protocols transport DMX over Ethernet, Art-Net and E1.31, but the page argues that neither solves all of the scaling and synchronization problems for large distributed RGB systems.

Issues called out by the original page include:

- Small number of lights controlled per DMX universe. Assuming 24-bit RGB data, only 170 nodes per universe, and fewer for wider pixel formats.
- Small number of DMX universes, with a maximum of `256 * 170 = 43,520` nodes.
- Low maximum update rate of around `45 Hz`, with unspecified control of actual data rate.
- No synchronization across DMX universes, so data transmitted at different times is not displayed at the same time across a large installation.

The upstream page also notes that Art-Net v4 was later updated to address some of these issues.

## Efficiency

The original page compares DDP against Art-Net and E1.31 using protocol efficiency defined as usable RGB payload divided by total bytes transmitted.

Base transport overhead is described as:

- Ethernet: `66` bytes total overhead
- IP: `20` bytes
- UDP: `8` bytes

Example given for E1.31:

```text
efficiency = 512 / (66 + 126 + 512) = 72.7%
```

The page then estimates the maximum number of RGB pixels addressable at `45 fps` on `100 Mbit` Ethernet.

| Protocol | Header length | Max data per packet | Efficiency | Pixels at 45 fps on 100M net |
| --- | ---: | ---: | ---: | ---: |
| E1.31 | 126 | 512 | 72.7% | 67,340 |
| Art-Net | 18 | 512 | 85.9% | 79,542 |
| DDP | 10 | 1440 | 94.9% | 87,950 |

The page also argues that broadcast or multicast support is not necessarily a practical efficiency win for pixel displays, because pixel controller outputs typically carry unique data per device. It further notes that multicast is less reliable on Wi-Fi because packets are not retransmitted the way unicast traffic is.

Quoted in the original page from a Cisco white paper:

> Wi-Fi unicast retransmission can reduce final packet loss significantly, while multicast does not provide a retransmission mechanism, making packet loss much more prominent for multicast traffic.

## DDP Design Philosophy

The stated goal is to create a small, simple, extensible protocol for distributing and synchronizing data across multiple display devices.

Key principles described on the page:

- Implementations can choose different levels of protocol support depending on application needs and processing resources.
- The protocol should scale from very small installations up to venue-scale RGB video displays and other device types.
- Data may come either from the packet itself or from storage local to the display device.
- Data is typed and can represent on or off, grayscale, RGB, commands, sequence numbers, directional information, or mixed uses.
- The protocol should support device status, configuration, and management.

## Definitions Used In This Document

- **Controller:** generally, a system that sends data to and controls a display.
- **Display:** generally, a system that receives and displays data from controllers.

A device can operate as both a controller and a display.

## Protocol Operation

The protocol is packet-based and is intended to work over UDP. The page states that all implementations should support UDP. It also notes that the same header format can be used over TCP when higher reliability is needed.

Operational points called out on the page:

- Many display applications can tolerate a low level of packet loss; use TCP if needed.
- Data is generally sent using direct IP destination addresses.
- Broadcast should not be used unless the same data is intended for all destinations.
- Data is transmitted to displays in blocks, each specifying a length and offset within an output frame buffer.
- Blocks can be sent in any order until the remote frame buffer is filled.
- The buffer is not cleared between display commands, which allows partial updates that only send changed regions.
- The protocol can also reference storage on the display device instead of carrying the actual data in the packet.

A display not using synchronization can display data as it is received.

The page describes two optional synchronization mechanisms:

### Push Flag

Sending the Push flag tells a device to display its data buffer immediately.

- For a single display, Push can be sent with a data packet, often the last packet in a multi-block frame transfer.
- For multiple displays, Push can be broadcast without payload so that all devices display their frame buffers simultaneously.

The page notes that this method is appropriate when all display devices are on a single low-latency network that supports broadcasts.

### Timecode

A timecode may be sent along with the Push flag to instruct the display device when to perform the final Push and display the data. The page specifies an NTP-based time representation and notes that all participating devices need synchronized time for this mode.

## Source And Destination IDs

Displays use source and destination IDs to specify where data is read from or written to. The page gives examples such as:

- Multiple physical output devices on the same display system
- Configuration and status regions
- Flash memory used for remote code updates
- Sub-regions within a larger display

Example from the page: an RGB video display might use ID `1`, and ID `2` could represent a smaller corner region that can be updated independently and possibly from a different controller.

## Status, Configuration And Management

The upstream page emphasizes that controller-to-display data transmission is kept short and simple, while optional higher-level functions are implemented with JSON formatted data.

## Port Numbers

Displays always receive packets on UDP or TCP port `4048`. Controllers can send from any source port. A dual controller/display device may use `4048` for both source and destination packets.

## Packet Format

All packets use a `10` byte header, or `14` bytes if the Timecode field is present.

### Byte 0: Flags

```text
V V x T S R Q P
```

- `V V`: 2-bit protocol version. The page specifies version `1` (`01`).
- `x`: reserved.
- `T`: timecode field added to end of header. If `T` and `P` are set, Push occurs at the specified time.
- `S`: storage flag. If set, data comes from storage rather than the packet data field.
- `R`: reply flag. Marks a reply to a query packet. Always set when any packet is sent by a display. If Reply is set, Query is ignored.
- `Q`: query flag. Requests `len` bytes from `ID` at `offset`. No data field follows the header.
- `P`: push flag, used for display synchronization or to mark the last packet of a reply.

### Byte 1: Sequence Number

```text
x x x x n n n n
```

- Upper 4 bits are reserved and should be zero.
- Lower 4 bits carry a sequence number from `1` to `15`, or `0` if not used.
- The sequence number should increment with each new packet.
- A sender may intentionally duplicate packets with the same sequence number and DDP header for redundancy.
- A receiver may ignore back-to-back duplicates.
- A sequence number of `0` means the sequence field is ignored.

### Byte 2: Data Type

```text
C R TTT SSS
```

- `C`: `0` for standard types, `1` for customer-defined types.
- `R`: reserved and should be `0`.
- `TTT`: base data type.
- `SSS`: size in bits per pixel element.

Standard type values shown on the page:

- `000`: undefined
- `001`: RGB
- `010`: HSL
- `011`: RGBW
- `100`: grayscale

Size values shown on the page:

- `0`: undefined
- `1`: 1 bit
- `2`: 4 bits
- `3`: 8 bits
- `4`: 16 bits
- `5`: 24 bits
- `6`: 32 bits

### Byte 3: Source Or Destination ID

Values described by the page:

- `0`: reserved
- `1`: default output device
- `2-249`: custom IDs, possibly defined via JSON configuration
- `246`: JSON control, read/write
- `250`: JSON config, read/write
- `251`: JSON status, read only
- `254`: DMX transit
- `255`: all devices

### Bytes 4-7: Data Offset

`32-bit` byte offset, MSB first.

### Bytes 8-9: Data Length

`16-bit` data length, MSB first.

- For write packets, this is the size of the following data field.
- For queries, this is the number of bytes requested, and no data field follows the header.

### Optional Bytes 10-13: Timecode

If the `T` flag is set, the header is extended by `4` bytes for timecode. These bytes are not counted in `data length`.

After the header, the packet data begins immediately.

## To Write To An ID

Send one or more data packets containing type, ID, offset, length, and payload until the remote frame buffer is filled. Set the Push flag on the last packet, or broadcast a Push packet to multiple devices.

## To Read From An ID

An ID may be readable if supported by the display. This can be used for reading frame buffer contents, JSON configuration, JSON status, and similar data.

The page describes the flow as:

1. Send a packet with the Query flag set.
2. Set the ID to read from.
3. Set `offset` to the starting byte offset.
4. Set `data length` to the requested byte count.

The device replies with a data packet with the Reply bit set. The reply offset should match the query offset. The reply length may be shorter than requested or zero if no data is available. If the Push flag is set on the reply, that marks the end of the device data.

If reading is not supported, the page says the device should reply with `offset = 0`, `length = 0`, and the Push flag set.

## Discovery

The page describes discovery as querying the JSON Status ID and collecting replies.

Directed discovery:

- Send a read packet for JSON Status to a specific device.
- A reply indicates the server exists.

A display that has powered up may also broadcast a short JSON Status update reply such as:

```json
{"status":{"update":"change","state":"up"}}
```

Broadcast discovery:

- Broadcast a JSON Status query.
- Collect replies from all displays.
- The page suggests displays delay reply by a number of milliseconds equal to the last byte of the device MAC address.
- Controllers should wait about half a second for replies.

## Displaying Data From Local Storage

If the Storage flag is set, the payload does not contain display data directly. Instead, the data field identifies a storage unit, such as a name, number, or URL, and the offset indicates where reading begins inside that storage unit. The display reads enough data to fill the target output buffer for the specified ID.

## Timecode Usage

Use and support of timecodes is optional.

The page defines the timecode as the middle `32` bits of `64-bit` NTP time:

- `16` bits of seconds
- `16` bits of fractional seconds

Rationale given on the page:

- `16` bits of seconds covers `1092` minutes, which is more than enough for deciding whether a packet is early or late in a real-time protocol.
- `16` bits of fractions yields about `15` microsecond resolution, which is sufficient for display timing.

When writing data with timecode:

- Set the Timecode flag.
- Append `4` bytes of MSB-first timecode after the base header.
- Use timecode only with Push.

The page notes that late packets should still be written into the device frame buffer, while the receiver may decide whether or not to display them and how to interpret lateness.

## DMX Legacy Mode

The page describes DDP as a possible eventual replacement for DMX-over-Ethernet protocols, while still defining a legacy transport mode for DMX.

Legacy DMX mapping described by the page:

- Send DMX packets to ID `254`.
- Use the data offset field for the DMX universe number, represented as a `32-bit` unsigned integer.
- Include DMX data, including the start code, in the data field.
- Maximum DMX payload noted on the page is `513` bytes.

A controller may send DMX packets to a display, and a display may send unsolicited reply packets with DMX data back to a controller to support DMX RDM transit.

## Data Types

The upstream page includes Data Types in its section list. The typed payload model shown in the packet format section can be summarized as follows:

- The type byte combines a customer-defined bit, reserved bit, a `3-bit` base type, and a `3-bit` element size.
- Standard base types documented on the page are undefined, RGB, HSL, RGBW, and grayscale.
- Element sizes documented on the page range from undefined through `1`, `4`, `8`, `16`, `24`, and `32` bits.

## Configuration, Status And Control

Higher-level management functions are sent and received using JSON. The page says JSON support is optional, but minimum discovery support should still follow the Discovery section.

The page notes that the schemas described there were implemented in Minleon products.

### Status

Status is read-only and can be returned when queried. A device can also send status updates when state changes, depending on configuration.

Example schema shown on the page:

```json
{
  "status": {
    "man": "device-manufacturer-string",
    "mod": "device-model-string",
    "ver": "device-version-string",
    "mac": "xx:xx:xx:xx:xx:xx:xx",
    "push": true,
    "ntp": true
  }
}
```

The page also notes that a status request may contain JSON hints such as a MAC address, for example when an unconfigured device may not yet know how to reply on the correct IP network.

Example hint payload described on the page:

```json
{"mac":"xx:xx:xx:xx:xx:xx"}
```

### Config

Configuration is read/write. Reading returns the entire configuration, while writes can replace all or only part of the configuration.

Example configuration topics called out by the page:

- Number of lights and strings
- Allowed data types and type mappings
- ID lists and display regions
- Timecode support
- Network settings
- Output port layout

Partial example from the page:

```json
{
  "config": {
    "ip": "a.b.c.d",
    "nm": "a.b.c.d",
    "gw": "a.b.c.d",
    "ports": [
      {
        "port": 1,
        "ts": 1,
        "l": 50,
        "ss": 1
      }
    ]
  }
}
```

Example reboot command shown on the page:

```json
{"config":{"reboot":1}}
```

### Control

The page states that the Minleon Wi-Fi controller accepts control packets on ID `246`.

Example control schema described on the page:

```json
{
  "control": {
    "fx": "effect-name",
    "int": 100,
    "spd": 100,
    "dir": 0,
    "colors": [
      { "r": 255, "g": 0, "b": 0 },
      { "r": 0, "g": 255, "b": 0 }
    ],
    "save": 1,
    "power": 1
  }
}
```

The page notes:

- `power` should be sent by itself with no other keywords.
- Sending `fx` will turn power back on if it was off.
- Up to `3` custom RGB color sets may be provided for effects.

Example effect-selection payload shown on the page:

```json
{
  "control": {
    "fx": "Multi Chaser",
    "int": 100,
    "colors": [
      { "r": 255, "g": 0, "b": 0 },
      { "r": 0, "g": 255, "b": 0 }
    ]
  }
}
```

The page also describes a favorites list payload:

```json
{
  "control": {
    "favorites": [
      {
        "i": 1,
        "fx": "Multi Chaser",
        "t": 60,
        "int": 100,
        "colors": [
          { "r": 255, "g": 0, "b": 0 },
          { "r": 0, "g": 255, "b": 0 }
        ]
      },
      {
        "i": 2,
        "fx": "Shift",
        "t": 60,
        "int": 100,
        "colors": [
          { "r": 0, "g": 255, "b": 255 },
          { "r": 20, "g": 20, "b": 20 }
        ]
      }
    ]
  }
}
```

The page says the entire favorites list can also be read by sending a query packet to the Control ID.

## Security

No security is provided. The page states that many lighting systems run on private networks that are not connected to the Internet and may be dedicated to lighting control to ensure sufficient bandwidth.

## Open Protocol

DDP is described as an open protocol that may be freely used and implemented by anyone.

## References

- [JavaScript Object Notation (JSON)](http://www.json.org/)
- [Network Time Protocol (NTP)](http://www.ntp.org/)
- DMX specification, DMX512-A. See [Wikipedia](http://en.wikipedia.org/wiki/DMX512).
- ANSI E.131 ACN spec. See [Wikipedia](http://en.wikipedia.org/wiki/Architecture_for_Control_Networks).
- Art-Net specification. The page points readers to the author's web site and notes that version 4 is the latest.
- DDP implementations for [Cinder](https://github.com/naychrist/Cinder-Ddp) and [OF](https://github.com/naychrist/ofxDdp) on GitHub.

## Comments

The upstream page asks readers to direct comments or questions to `mark at three(the digit)waylabs.com`.

## Sample Code

The page includes C-style example code and header definitions.

### Header Definitions

```c
#define DDP_PORT 4048

#define DDP_HEADER_LEN (sizeof(struct ddp_hdr_struct))
#define DDP_MAX_DATALEN (480*3)   // fits nicely in an ethernet packet

#define DDP_FLAGS1_VER     0xc0   // version mask
#define DDP_FLAGS1_VER1    0x40   // version=1
#define DDP_FLAGS1_PUSH    0x01
#define DDP_FLAGS1_QUERY   0x02
#define DDP_FLAGS1_REPLY   0x04
#define DDP_FLAGS1_STORAGE 0x08
#define DDP_FLAGS1_TIME    0x10

#define DDP_ID_DISPLAY     1
#define DDP_ID_CONFIG      250
#define DDP_ID_STATUS      251

struct ddp_hdr_struct {
    byte flags1;
    byte flags2;
    byte type;
    byte id;
    byte offset1;  // MSB
    byte offset2;
    byte offset3;
    byte offset4;
    byte len1;     // MSB
    byte len2;
};
```

### Discovery Example

```c
struct ddp_hdr_struct dh;
unsigned char *databuf;

dh.flags1 = DDP_FLAGS1_VER1 | DDP_FLAGS1_QUERY;
dh.id     = DDP_ID_STATUS;
dh.offset = 0;
dh.len    = 0;
UDP_SEND(255.255.255.255, DDP_PORT, dh, databuf);
```

Example reply payload described on the page:

```json
{"status":{"man":"Minleon","mod":"NDB","ver":"1.0"}}
```

### Displaying Data Example

```c
int NDEVICES;
int LIGHTS_PER_DEVICE;
byte RGBDATA[BUFLEN];

rgbdata_index = 0;
for (devnum = 0; devnum < NDEVICES; devnum++)
{
    output_byte_count = 0;
    frame_offset = 0;

    for (i = 0; i < LIGHTS_PER_DEVICE; i++)
    {
        databuf[output_byte_count++] = RGBDATA[rgbdata_index++];
        databuf[output_byte_count++] = RGBDATA[rgbdata_index++];
        databuf[output_byte_count++] = RGBDATA[rgbdata_index++];

        if (output_byte_count > (DDP_MAX_DATALEN - 3))
        {
            dh.flags1 = DDP_FLAGS1_VER1;
            dh.id     = DDP_ID_DISPLAY;
            dh.type   = 1;
            dh.offset = frame_offset;
            dh.len    = output_byte_count;

            if ((NDEVICES == 1) && (i == (LIGHTS_PER_DEVICE - 1)))
            {
                dh.flags1 |= DDP_FLAGS1_PUSH;
            }

            UDP_SEND(ip_addr(devnum), DDP_PORT, dh, databuf);
            frame_offset += output_byte_count;
            output_byte_count = 0;
        }
    }

    if (output_byte_count > 0)
    {
        dh.flags1 = DDP_FLAGS1_VER1;
        dh.id     = DDP_ID_DISPLAY;
        dh.type   = 1;
        dh.offset = frame_offset;
        dh.len    = output_byte_count;

        if (NDEVICES == 1)
        {
            dh.flags1 |= DDP_FLAGS1_PUSH;
        }

        UDP_SEND(ip_addr(devnum), DDP_PORT, dh, databuf);
    }
}

if (NDEVICES > 1)
{
    dh.flags1 = DDP_FLAGS1_VER1 | DDP_FLAGS1_PUSH;
    dh.id     = DDP_ID_DISPLAY;
    dh.offset = 0;
    dh.len    = 0;
    UDP_SEND(local_IP_broadcast_address, DDP_PORT, dh, databuf);
}
```