// Copyright (c) OrbiterXR contributors
// Licensed under the MIT License

// ======================================================================
//                     ORBITER SOFTWARE DEVELOPMENT KIT
// VesselCallbackAPI.h
// Optional callback registration for VESSEL2 - VESSEL4 vessels
// ======================================================================

/**
 * \file VesselCallbackAPI.h
 * \brief Run-time callback registration for vessels derived from VESSEL2,
 *   VESSEL3 or VESSEL4, in an add-on which must also load on an Orbiter
 *   version without this feature.
 *
 * The functions of this header look the Orbiter entry points up by name when
 * they are called. The add-on does not import them, so it still loads where
 * they are missing; the functions then return \e false and the vessel keeps
 * receiving its clbk* virtual methods.
 * \note This header is not part of Orbitersdk.h. Include it after that header.
 *   An add-on which does not need to load on such an Orbiter version should
 *   derive from \ref VESSELEXT instead.
 */

#ifndef __VESSELCALLBACKAPI_H
#define __VESSELCALLBACKAPI_H

#include <windows.h>
#include "VesselAPI.h"

namespace vesselcallback {

/// \name Types of the Orbiter entry points
/// The names and types are part of the binary interface and never change.
//@{
using RegisterVesselCallbackProc = bool (*)(VESSEL *vessel, int id, VesselCallbackFn fn, void *context);
using UnregisterVesselCallbackProc = bool (*)(VESSEL *vessel, int id);
using VesselCallbackSupportedProc = bool (*)(int id);
//@}

/// \brief Looks up an entry point of the running Orbiter, null if it has none of that name
template<class Proc>
Proc FindCoreProc (const char *name)
{
	// The executable is the module that add-ons import the Orbiter API from
	return reinterpret_cast<Proc>(GetProcAddress (GetModuleHandle (NULL), name));
}

/**
 * \brief Registers a free function (or captureless lambda) as a callback of a
 *   VESSEL2 - VESSEL4 vessel. It is called instead of the virtual method.
 * \param vessel vessel interface returned by ovcInit
 * \param fn callback function
 * \param context value passed to \a fn as its first argument
 * \return \e false if the running Orbiter has no callback registration or does
 *   not know the callback, \a fn is null, or \a vessel is not the vessel's
 *   module interface. The previous binding is kept in that case.
 * \note Orbiter accepts registrations from clbkSetClassCaps on. In the vessel's
 *   constructor and in ovcInit the function returns \e false.
 * \note Only calls made by the Orbiter core reach the registered function. Another
 *   module which calls the virtual method gets the virtual method.
 */
template<class Tag>
bool Register (VESSEL2 *vessel, Fn<Tag> fn, void *context)
{
	const auto proc = FindCoreProc<RegisterVesselCallbackProc> ("oapiRegisterVesselCallback");
	return proc && proc (vessel, Tag::Id, reinterpret_cast<VesselCallbackFn>(fn), context);
}

/**
 * \brief Registers a member function of a VESSEL2 - VESSEL4 vessel class as a
 *   callback. It is called instead of the virtual method.
 * \param vessel vessel interface returned by ovcInit, normally \e this
 * \return see the overload for free functions
 * \note The signature of \a Method must match that of \a Tag exactly.
 */
template<class Tag, auto Method, class T>
bool Register (T *vessel)
{
	static_assert (Matches<Tag, Method>,
		"the member function does not have the signature of the callback");
	using Class = typename Member<decltype (Method)>::Class;
	return Register<Tag> (vessel,
		&Abi<typename Tag::Signature>::template MemberThunk<Class, Method>,
		static_cast<Class*>(vessel));
}

/**
 * \brief Restores the virtual method of a callback.
 * \param vessel vessel interface returned by ovcInit
 * \return \e false if the running Orbiter has no callback registration or does
 *   not know the callback, or \a vessel is not the vessel's module interface.
 */
template<class Tag>
bool Unregister (VESSEL2 *vessel)
{
	const auto proc = FindCoreProc<UnregisterVesselCallbackProc> ("oapiUnregisterVesselCallback");
	return proc && proc (vessel, Tag::Id);
}

/// \brief Returns \e true if the running Orbiter can register the callback \a Tag
template<class Tag>
bool Supported ()
{
	const auto proc = FindCoreProc<VesselCallbackSupportedProc> ("oapiVesselCallbackSupported");
	return proc && proc (Tag::Id);
}

} // namespace vesselcallback

#endif // !__VESSELCALLBACKAPI_H
