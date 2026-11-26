import logging
import resource
import time
from functools import wraps

log = logging.getLogger("radio.operations")


def measured_job(function):
    @wraps(function)
    def run(self, *args, **kwargs):
        start = time.monotonic()
        outcome = "failed"
        try:
            value = function(self, *args, **kwargs)
            outcome = "ok"
            return value
        finally:
            log.info(
                "job=%s outcome=%s duration_ms=%d maxrss_kib=%d",
                self.__module__.split(".")[-1],
                outcome,
                (time.monotonic() - start) * 1000,
                resource.getrusage(resource.RUSAGE_SELF).ru_maxrss,
            )

    return run


def request_metrics(get_response):
    def wrapped(request):
        start = time.monotonic()
        response = get_response(request)
        match = request.resolver_match
        if match and match.func.__module__ == "radio.views":
            log.info(
                "endpoint=%s status=%s duration_ms=%d",
                match.func.__name__,
                response.status_code,
                (time.monotonic() - start) * 1000,
            )
        return response

    return wrapped
