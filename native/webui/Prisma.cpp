#include "PCH.h"

#include "Bridge.h"
#include "Frameworks.h"
#include "PageScript.h"

// Prisma UI (Nexus 148718). Its API object is one shared instance whose interface order is fixed by
// PrismaUI_API.h (slot 0 = CreateView). Wrapping that slot sees every view any mod creates; the
// mod's own DOM-ready callback is still called first. Then the page gets our script and a JS
// listener of ours ("matAutoTranslate") through the same public API the owner uses.
namespace mcmat::webui::prisma
{
	namespace
	{
		using View = std::uint64_t;
		using DomReadyFn = void (*)(View);
		using JSCallback = void (*)(const char*);
		using ListenerFn = void (*)(const char*);

		enum class InterfaceVersion : std::uint8_t
		{
			kV1,
			kV2
		};

		// PrismaUI_API.h, IVPrismaUI1: only the slots we call, in their places.
		struct IVPrismaUI1
		{
			virtual View CreateView(const char* a_htmlPath, DomReadyFn a_onDomReady) noexcept = 0;            // 0
			virtual void Invoke(View a_view, const char* a_script, JSCallback a_callback) noexcept = 0;         // 1
			virtual void InteropCall(View a_view, const char* a_fn, const char* a_arg) noexcept = 0;            // 2
			virtual void RegisterJSListener(View a_view, const char* a_fn, ListenerFn a_callback) noexcept = 0;  // 3
		};

		using CreateViewFn = View (*)(IVPrismaUI1*, const char*, DomReadyFn);

		IVPrismaUI1*                       g_api = nullptr;
		CreateViewFn                       g_original = nullptr;
		std::mutex                         g_lock;
		std::unordered_map<View, DomReadyFn> g_owners;  // view -> its creator's DOM-ready callback (may be null)

		constexpr auto kListener = "matAutoTranslate";
		constexpr auto kSend = "function(s){var f=window.matAutoTranslate;if(typeof f==='function'){f(s);return true;}return false;}";

		void OnListener(const char* a_message)
		{
			if (a_message) {
				bridge::OnMessage(0, a_message);
			}
		}

		void Inject(View a_view)
		{
			if (!g_api || bridge::IsOff(0, a_view)) {
				return;
			}
			g_api->RegisterJSListener(a_view, kListener, OnListener);
			const auto script = PageScript(std::to_string(a_view), kSend);
			g_api->Invoke(a_view, script.c_str(), nullptr);
		}

		// Game thread (Prisma hands DOM ready over with AddTask).
		void OnDomReady(View a_view)
		{
			DomReadyFn owner = nullptr;
			{
				std::scoped_lock lock(g_lock);  // held by CreateView until the view is in the map
				if (const auto it = g_owners.find(a_view); it != g_owners.end()) {
					owner = it->second;
				}
			}
			if (owner) {
				owner(a_view);
			}
			try {
				Inject(a_view);
			} catch (...) {
				spdlog::error("prisma: could not add the script to view {}", a_view);
			}
		}

		// Called by other mods through a noexcept interface: nothing may escape.
		View CreateViewHook(IVPrismaUI1* a_this, const char* a_htmlPath, DomReadyFn a_onDomReady) noexcept
		{
			std::unique_lock<std::mutex> lock(g_lock, std::defer_lock);
			try {
				lock.lock();
			} catch (...) {
				return g_original(a_this, a_htmlPath, a_onDomReady);  // no wrapping, the page just stays as it is
			}
			const View view = g_original(a_this, a_htmlPath, OnDomReady);
			if (view != 0) {
				try {
					g_owners[view] = a_onDomReady;
					spdlog::info("prisma: page {} ({})", view, a_htmlPath ? a_htmlPath : "");
				} catch (...) {
				}
			}
			return view;
		}
	}

	void Install()
	{
		const auto module = ::GetModuleHandleW(L"PrismaUI.dll");
		if (!module) {
			return;
		}
		using RequestFn = void* (*)(InterfaceVersion);
		const auto request = reinterpret_cast<RequestFn>(::GetProcAddress(module, "RequestPluginAPI"));
		if (!request) {
			spdlog::warn("prisma: RequestPluginAPI not found");
			return;
		}
		g_api = static_cast<IVPrismaUI1*>(request(InterfaceVersion::kV1));
		if (!g_api) {
			spdlog::warn("prisma: no interface");
			return;
		}
		// The vtable must belong to PrismaUI.dll, or this is not the object we think it is.
		auto** vtable = *reinterpret_cast<void***>(g_api);
		HMODULE owner = nullptr;
		if (!::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
				reinterpret_cast<LPCWSTR>(vtable[0]), &owner) ||
			owner != module) {
			spdlog::warn("prisma: unexpected interface layout, pages will not be translated");
			g_api = nullptr;
			return;
		}
		MEMORY_BASIC_INFORMATION info{};
		::VirtualQuery(&vtable[0], &info, sizeof(info));
		const DWORD writable = (info.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) ? PAGE_EXECUTE_READWRITE : PAGE_READWRITE;
		DWORD old = 0;
		if (!::VirtualProtect(&vtable[0], sizeof(void*), writable, &old)) {
			spdlog::warn("prisma: could not wrap CreateView");
			g_api = nullptr;
			return;
		}
		g_original = reinterpret_cast<CreateViewFn>(vtable[0]);
		vtable[0] = reinterpret_cast<void*>(&CreateViewHook);
		::VirtualProtect(&vtable[0], sizeof(void*), old, &old);
		::FlushInstructionCache(::GetCurrentProcess(), &vtable[0], sizeof(void*));

		// On the game thread, like the mods that own the pages.
		bridge::SetSender(0, [](std::uint64_t a_view, const std::string& a_script) {
			SKSE::GetTaskInterface()->AddTask([a_view, a_script]() {
				if (g_api) {
					g_api->Invoke(a_view, a_script.c_str(), nullptr);
				}
			});
		});
		spdlog::info("prisma: found, pages will be translated");
	}
}
