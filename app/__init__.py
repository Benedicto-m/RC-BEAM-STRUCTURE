from flask import Flask


def create_app() -> Flask:
    app = Flask(__name__)
    app.config["MAX_CONTENT_LENGTH"] = 16 * 1024   # 16 Ko max par requete
    from .routes import bp
    app.register_blueprint(bp)
    return app
