// ---------------------------------------------------------------------------
//  Project configuration - team information.
//  (The README, the in-app Report page and the printout read these values.)
// ---------------------------------------------------------------------------
window.MADAR_CONFIG = {
  projectName: "MADAR",
  course: "Data Structures (CF216)",
  university: "Innovation University - Faculty of Computers & IT",
  // One entry per team member.
  team: [
    { name: "Haneen Mostafa Ibrahim", id: "25030059", group: "G2" },
    { name: "Shahd Hossam Mohamed", id: "25030277", group: "G2" },
    { name: "Mariam Ahmed Fathy", id: "25030088", group: "G16", leader: true }
  ],
  // Optional: a real Earth texture. Put an equirectangular image (e.g. NASA "Blue Marble")
  // next to index.html and set its file name here. Opened from a web server it is used
  // automatically; opened by double-click the browser blocks it and the built-in
  // procedural globe is used instead.
  earthTexture: "assets/earth.jpg",
  // Public, CORS-enabled copy tried when the local file is missing (NASA Blue Marble).
  earthTextureFallbackUrls: [
    "https://unpkg.com/three-globe@2.31.0/example/img/earth-blue-marble.jpg",
    "https://cdn.jsdelivr.net/npm/three-globe@2.31.0/example/img/earth-blue-marble.jpg"
  ]
};
