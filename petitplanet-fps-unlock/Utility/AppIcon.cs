namespace petitplanet_fps_unlock.Utility
{
    /// <summary>
    /// The game icon (Resources\app.ico, all sizes), also the exe icon (ApplicationIcon).
    /// Loaded from the embedded .ico instead of the exe so every size is available: an icon extracted from the exe
    /// only has one image, which looks blurry once Windows scales it for the title bar or the tray.
    /// </summary>
    internal static class AppIcon
    {
        private const string ResourceName = "app.ico";

        /// <summary>Icon with every image of the .ico; forms pick the large and small image from it.</summary>
        public static Icon Create() => Load(stream => new Icon(stream));

        /// <summary>Icon with the image closest to <paramref name="size"/> (e.g. the tray icon).</summary>
        public static Icon Create(Size size) => Load(stream => new Icon(stream, size));

        private static Icon Load(Func<Stream, Icon> create)
        {
            using var stream = typeof(AppIcon).Assembly.GetManifestResourceStream(ResourceName);
            return stream != null ? create(stream) : (Icon)SystemIcons.Application.Clone();
        }
    }
}
