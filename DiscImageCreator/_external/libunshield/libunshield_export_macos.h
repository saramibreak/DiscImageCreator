
#ifndef UNSHIELD_API_H
#define UNSHIELD_API_H

#ifdef LIBUNSHIELD_STATIC_DEFINE
#  define UNSHIELD_API
#  define LIBUNSHIELD_NO_EXPORT
#else
#  ifndef UNSHIELD_API
#    ifdef libunshield_EXPORTS
        /* We are building this library */
#      define UNSHIELD_API __attribute__((visibility("default")))
#    else
        /* We are using this library */
#      define UNSHIELD_API __attribute__((visibility("default")))
#    endif
#  endif

#  ifndef LIBUNSHIELD_NO_EXPORT
#    define LIBUNSHIELD_NO_EXPORT __attribute__((visibility("hidden")))
#  endif
#endif

#ifndef LIBUNSHIELD_DEPRECATED
#  define LIBUNSHIELD_DEPRECATED __attribute__ ((__deprecated__))
#endif

#ifndef LIBUNSHIELD_DEPRECATED_EXPORT
#  define LIBUNSHIELD_DEPRECATED_EXPORT UNSHIELD_API LIBUNSHIELD_DEPRECATED
#endif

#ifndef LIBUNSHIELD_DEPRECATED_NO_EXPORT
#  define LIBUNSHIELD_DEPRECATED_NO_EXPORT LIBUNSHIELD_NO_EXPORT LIBUNSHIELD_DEPRECATED
#endif

/* NOLINTNEXTLINE(readability-avoid-unconditional-preprocessor-if) */
#if 0 /* DEFINE_NO_DEPRECATED */
#  ifndef LIBUNSHIELD_NO_DEPRECATED
#    define LIBUNSHIELD_NO_DEPRECATED
#  endif
#endif

#endif /* UNSHIELD_API_H */
