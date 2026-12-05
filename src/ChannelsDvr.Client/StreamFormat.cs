namespace ChannelsDvr.Client;

public enum StreamFormat
{
    /// <summary>
    /// The original MPEG transport stream, with no transcode.
    /// For recordings, the server supports HTTP range requests, so a player can seek.
    /// </summary>
    MpegTs,

    /// <summary>
    /// An HLS master playlist. The server transcodes to H.264 and AAC for each variant, except the
    /// first variant, which copies the video.
    /// </summary>
    Hls,
}
