#include "Global.h"
#include "Rewind.h"

#include <cstring>

// FTL's images loaded the first time the game asks for one (REWIND_LAZY_IMAGES, on in every build: CMakeLists.txt), as
// FTL: Hyperspace's LazyResourceLoading.cpp does it. At the start FTL loads every
// file of ftl.dat it will need (ResourceControl::PreloadResources): its 2,837 images (img/) are most of the work,
// decoding them most of that, and a game, or a demo watched, needs a part of them at a time (a demo in the browser
// none for a while: no main menu, no hangar). The game starts seconds sooner and holds fewer. FTL itself loads an
// image its table doesn't have when the game asks for it (GetImageId, ImageExists, GetShipImageId: LoadImage), so the
// start leaves them out: PreloadResources, FTL's own, sees ftl.dat's files without them (the package's file list,
// filtered while it runs). Fonts, sounds and music load as before.
//
// The image table then fills while a demo plays, and a keyframe's restore would take back what it gained since
// (ResourceControl's maps are global variables, their entries in the arena) but not the platform layer's textures
// behind it (outside): every seek back would load those images again and leave the old ones behind. So the table lies
// outside the arena and the snapshots, as the platform layer's memory does: ResourceControl's two image maps are left
// out of the snapshots, and what FTL allocates in its image functions goes to the C runtime's heap (OutsideArena). A
// restore leaves the table as it is: it only grows, and an entry of an image the restored game hasn't asked for yet is
// one it finds there when it does. (An image FTL unloads stays loaded while keyframes are kept: RewindMemory.cpp's
// UnloadImage.) Only ResourceControl's own functions read or change the two maps (FTL 1.6.22's code, by disassembly).
//
// The state hashes are the same as with every image loaded at the start: no game logic reads the table but through
// those functions, which load what they don't find, and the hash reads the game's fields, not where they lie.
#ifdef REWIND_LAZY_IMAGES
namespace Rewind
{
    namespace Images
    {
        static PackageListStartFunc g_listStart = nullptr;
        static PackageListNextFunc g_listNext = nullptr;
        static uint32_t g_left = 0;   // images the current listing left out

        static bool IsImage(const char *name)
        {
            return name && (name[0] | 0x20) == 'i' && (name[1] | 0x20) == 'm' && (name[2] | 0x20) == 'g' && name[3] == '/';
        }

        static void ListStart(PackageModuleInfo *module)
        {
            g_left = 0;
            g_listStart(module);
        }

        static const char *ListNext(PackageModuleInfo *module)
        {
            const char *name;
            while (IsImage(name = g_listNext(module))) ++g_left;
            return name;
        }

    }
}

HOOK_METHOD_PRIORITY(ResourceControl, PreloadResources, -9000, (bool preloadPlayerShips) -> bool)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ResourceControl::PreloadResources -> Begin (RewindImages.cpp)\n")
    Rewind::Memory::LeaveOut(&images, sizeof(images), "FTL's image table (ResourceControl::images)");
    Rewind::Memory::LeaveOut(&imageData, sizeof(imageData), "FTL's image table (ResourceControl::imageData)");
    if (!package || !package->list_files_start || !package->list_files_next)
    {
        Rewind::Log("Images: FTL's package has no file list: every image loads at the start");
        return super(preloadPlayerShips);
    }
    Rewind::Images::g_listStart = package->list_files_start;
    Rewind::Images::g_listNext = package->list_files_next;
    package->list_files_start = &Rewind::Images::ListStart;
    package->list_files_next = &Rewind::Images::ListNext;
    bool ok = super(preloadPlayerShips);
    package->list_files_start = Rewind::Images::g_listStart;
    package->list_files_next = Rewind::Images::g_listNext;
    Rewind::Log("Images: %u of FTL's images left to load as the game first asks for them", Rewind::Images::g_left);
    return ok;
}

// ResourceControl's functions that change its image table: what they allocate goes outside the arena.
HOOK_METHOD_PRIORITY(ResourceControl, GetImageId, -9000, (const std::string &dir) -> GL_Texture *)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ResourceControl::GetImageId -> Begin (RewindImages.cpp)\n")
    GL_Texture *texture;
    {
        Rewind::Memory::OutsideArena outside;
        texture = super(dir);
    }
    return texture;
}

HOOK_METHOD_PRIORITY(ResourceControl, ImageExists, -9000, (const std::string &name) -> bool)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ResourceControl::ImageExists -> Begin (RewindImages.cpp)\n")
    Rewind::Memory::OutsideArena outside;
    return super(name);
}

HOOK_METHOD_PRIORITY(ResourceControl, GetShipImageId, -9000, (const std::string &name) -> GL_Texture *)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ResourceControl::GetShipImageId -> Begin (RewindImages.cpp)\n")
    Rewind::Memory::OutsideArena outside;
    return super(name);
}

HOOK_METHOD_PRIORITY(ResourceControl, EnsureImageLoaded, -9000, (const std::string &filename) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ResourceControl::EnsureImageLoaded -> Begin (RewindImages.cpp)\n")
    Rewind::Memory::OutsideArena outside;
    super(filename);
}

HOOK_METHOD_PRIORITY(ResourceControl, LoadImage, -9000, (const std::string &path) -> GL_Texture *)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ResourceControl::LoadImage -> Begin (RewindImages.cpp)\n")
    Rewind::Memory::OutsideArena outside;
    return super(path);
}

HOOK_METHOD_PRIORITY(ResourceControl, BindImage, -9000, (const std::string &name, int image) -> bool)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ResourceControl::BindImage -> Begin (RewindImages.cpp)\n")
    Rewind::Memory::OutsideArena outside;
    return super(name, image);
}

// (Its map's operator[] adds an entry for a texture it doesn't have.)
HOOK_METHOD_PRIORITY(ResourceControl, GetImageData, -9000, (GL_Texture *tex) -> ImageDesc)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ResourceControl::GetImageData -> Begin (RewindImages.cpp)\n")
    Rewind::Memory::OutsideArena outside;
    return super(tex);
}

HOOK_METHOD_PRIORITY(ResourceControl, LoadImageFromResourceFile, -9000, (const std::string &name, const std::string &pathPrefix) -> GL_Texture *)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ResourceControl::LoadImageFromResourceFile -> Begin (RewindImages.cpp)\n")
    Rewind::Memory::OutsideArena outside;
    return super(name, pathPrefix);
}

HOOK_METHOD_PRIORITY(ResourceControl, BindAtlases, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ResourceControl::BindAtlases -> Begin (RewindImages.cpp)\n")
    Rewind::Memory::OutsideArena outside;
    super();
}

HOOK_METHOD_PRIORITY(ResourceControl, LoadShipsFinish, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ResourceControl::LoadShipsFinish -> Begin (RewindImages.cpp)\n")
    Rewind::Memory::OutsideArena outside;
    super();
}

HOOK_METHOD_PRIORITY(ResourceControl, ClearDynamicImages, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ResourceControl::ClearDynamicImages -> Begin (RewindImages.cpp)\n")
    Rewind::Memory::OutsideArena outside;
    super();
}
#endif
