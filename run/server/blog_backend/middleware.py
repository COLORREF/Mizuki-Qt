class WasmIsolationMiddleware:
    """Local WASM preview: enable SharedArrayBuffer/Pthreads, including errors."""

    def __init__(self, get_response):
        self.get_response = get_response

    def __call__(self, request):
        response = self.get_response(request)
        response['Cross-Origin-Opener-Policy'] = 'same-origin'
        response['Cross-Origin-Embedder-Policy'] = 'require-corp'
        response['Cross-Origin-Resource-Policy'] = 'same-origin'
        if request.path.endswith('.wasm') and response.status_code == 200:
            response['Content-Type'] = 'application/wasm'
        return response
