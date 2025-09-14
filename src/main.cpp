#include "Poco/Net/HTTPServer.h"
#include "Poco/Net/HTTPRequestHandler.h"
#include "Poco/Net/HTTPRequestHandlerFactory.h"
#include "Poco/Net/HTTPServerParams.h"
#include "Poco/Net/HTTPServerRequest.h"
#include "Poco/Net/HTTPServerResponse.h"
#include "Poco/Net/ServerSocket.h"
#include "Poco/Timestamp.h"
#include "Poco/DateTimeFormatter.h"
#include "Poco/DateTimeFormat.h"
#include "Poco/Exception.h"
#include "Poco/ThreadPool.h"
#include "Poco/Util/ServerApplication.h"
#include "Poco/Util/Option.h"
#include "Poco/Util/OptionSet.h"
#include "Poco/Util/HelpFormatter.h"
#include "Poco/URI.h"
#include "Poco/Path.h"
#include "Poco/File.h"
#include "Poco/FileStream.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <cmath>

using Poco::Net::ServerSocket;
using Poco::Net::HTTPRequestHandler;
using Poco::Net::HTTPRequestHandlerFactory;
using Poco::Net::HTTPServer;
using Poco::Net::HTTPServerRequest;
using Poco::Net::HTTPServerResponse;
using Poco::Net::HTTPServerParams;
using Poco::Timestamp;
using Poco::DateTimeFormatter;
using Poco::DateTimeFormat;
using Poco::ThreadPool;
using Poco::Util::ServerApplication;
using Poco::Util::Application;
using Poco::Util::Option;
using Poco::Util::OptionSet;
using Poco::Util::OptionCallback;
using Poco::Util::HelpFormatter;
using Poco::Net::HTTPResponse;

class HTMLTemplateManager {
private:
    std::string templatesPath;

public:
    HTMLTemplateManager() : templatesPath("templates/") {
    }

    std::string loadTemplate(const std::string& filename) {
        std::string fullPath = templatesPath + filename;

        std::ifstream file(fullPath);
        std::stringstream buffer;
        buffer << file.rdbuf();
        return buffer.str();
    }

    std::string replacePlaceholder(const std::string& template_str,
                                  const std::string& placeholder,
                                  const std::string& value) {
        std::string result = template_str;
        size_t pos = result.find(placeholder);
        if (pos != std::string::npos) {
            result.replace(pos, placeholder.length(), value);
        }
        return result;
    }

};


class CalculatorAPIHandler : public HTTPRequestHandler {

    HTMLTemplateManager templateManager;

    double performCalculation(double x, double y, const std::string& op, bool& valid, std::string& expression) {
        double result = 0;
        valid = true;

        if (op == "+") {
            result = x + y;
            expression = std::to_string(x) + " + " + std::to_string(y);
        }
        else if (op == "-") {
            result = x - y;
            expression = std::to_string(x) + " - " + std::to_string(y);
        }
        else if (op == "*") {
            result = x * y;
            expression = std::to_string(x) + " × " + std::to_string(y);
        }
        else if (op == "/") {
            if (y != 0) {
                result = x / y;
                expression = std::to_string(x) + " ÷ " + std::to_string(y);
            }
            else valid = false;
        }
        else if (op == "^") {
            result = std::pow(x, y);
            expression = std::to_string(x) + " ^ " + std::to_string(y);
        }
        else if (op == "sqrt") {
            if (x >= 0) {
                result = std::sqrt(x);
                expression = "√" + std::to_string(x);
            }
            else valid = false;
        }
        else if (op == "log") {
            if (x > 0) {
                result = std::log10(x);
                expression = "log₁₀(" + std::to_string(x) + ")";
            }
            else valid = false;
        }
        else if (op == "ln") {
            if (x > 0) {
                result = std::log(x);
                expression = "ln(" + std::to_string(x) + ")";
            }
            else valid = false;
        }
        else if (op == "sin") {
            result = std::sin(x * M_PI / 180.0); // Convert degrees to radians
            expression = "sin(" + std::to_string(x) + "°)";
        }
        else if (op == "cos") {
            result = std::cos(x * M_PI / 180.0);
            expression = "cos(" + std::to_string(x) + "°)";
        }
        else if (op == "tan") {
            result = std::tan(x * M_PI / 180.0);
            expression = "tan(" + std::to_string(x) + "°)";
        }
        else {
            valid = false;
        }

        return result;
    }


    public:
        void handleRequest(HTTPServerRequest& request, HTTPServerResponse& response) override {
            Poco::URI uri(request.getURI());
            auto params = uri.getQueryParameters();
            std::map <std::string, std::string> values;

            for (auto param: params) {
                values[param.first] = param.second;
            }
            try {
                double x = std::stod(values["x"]);
                double y = std::stod(values["y"]);
                std::string op = values["op"];

                bool valid;
                std::string expression;
                double result = performCalculation(x, y, op, valid, expression);

                // Log the operation
                Application::instance().logger().information(
                    "Calculation: %s = %f", expression, result);

                response.setContentType("text/html");
                std::ostream& ostr = response.send();

                std::string resultTemplate = templateManager.loadTemplate("result.html");
                std::string resultContent;

                if (valid) {
                    resultContent = "<div class=\"calculation-expression\">" + expression + "</div>";
                    resultContent += "<div class=\"result-success\">= <span class=\"result-value\">"
                                   + std::to_string(result) + "</span></div>";
                } else {
                    resultContent = "<div class=\"result-error\">❌ Error: Invalid operation or mathematical error</div>";
                    if (op == "/" && y == 0) {
                        resultContent += "<div style=\"text-align: center; margin-top: 10px; color: #666;\">Cannot divide by zero</div>";
                    } else if ((op == "log" || op == "ln") && x <= 0) {
                        resultContent += "<div style=\"text-align: center; margin-top: 10px; color: #666;\">Logarithm undefined for non-positive numbers</div>";
                    } else if (op == "sqrt" && x < 0) {
                        resultContent += "<div style=\"text-align: center; margin-top: 10px; color: #666;\">Square root undefined for negative numbers</div>";
                    }
                }

                std::string finalHTML = templateManager.replacePlaceholder(resultTemplate, "{{RESULT_CONTENT}}", resultContent);
                ostr << finalHTML;
            }
            catch (const std::exception& e) {
                response.setContentType("text/html");
                std::ostream& ostr = response.send();

                std::string resultTemplate = templateManager.loadTemplate("result.html");
                std::string errorContent = "<div class=\"result-error\">❌ Error: Invalid input format</div>";
                std::string finalHTML = templateManager.replacePlaceholder(resultTemplate, "{{RESULT_CONTENT}}", errorContent);
                ostr << finalHTML;
            }

        }
};

class CalculatorUIHandler : public HTTPRequestHandler {

    HTMLTemplateManager templateManager;

    public:
        void handleRequest(HTTPServerRequest& request, HTTPServerResponse& response) override {
            response.setContentType("text/html");
            std::ostream& ostr = response.send();
            ostr << templateManager.loadTemplate("calculator.html");

        }
};


class StaticFileHandler : public HTTPRequestHandler {
private:
    HTMLTemplateManager templateManager;

public:
    void handleRequest(HTTPServerRequest& request, HTTPServerResponse& response) override {
        std::string uri = request.getURI();

        if (uri == "/style.css") {
            response.setContentType("text/css");
            std::ostream& ostr = response.send();
            ostr << templateManager.loadTemplate("style.css");
        } else {
            response.setStatus(HTTPResponse::HTTP_NOT_FOUND);
            response.setContentType("text/plain");
            std::ostream& ostr = response.send();
            ostr << "File not found";
        }
    }
};


class CalculatorRequestHandlerFactory : public HTTPRequestHandlerFactory {
    public:
        HTTPRequestHandler* createRequestHandler(const HTTPServerRequest &request) override {
            std::string path = request.getURI();
            if (path.find("/calc") == 0)
                return new CalculatorAPIHandler;
            else if (path == "/style.css")
                return new StaticFileHandler;
            else
                return new CalculatorUIHandler;
        }
};


class HTTPTimeServer: public Poco::Util::ServerApplication
{
protected:
    void initialize(Application& self)
    {
        loadConfiguration("config.properties");
        ServerApplication::initialize(self);
    }

    void defineOptions(OptionSet& options)
    {
        ServerApplication::defineOptions(options);

        options.addOption(
        Option("help", "h", "display argument help information")
            .required(false)
            .repeatable(false)
            .callback(OptionCallback<HTTPTimeServer>(
                this, &HTTPTimeServer::handleHelp)));
    }

    void handleHelp(const std::string& name, const std::string& value)
    {
        HelpFormatter helpFormatter(options());
        helpFormatter.setCommand(commandName());
        helpFormatter.setUsage("OPTIONS");
        helpFormatter.setHeader(
            "A web server that serves the current date and time.");
        helpFormatter.format(std::cout);
        stopOptionsProcessing();
        _helpRequested = true;
    }

    int main(const std::vector<std::string>& args)
    {
        if (!_helpRequested)
        {
            unsigned short port = static_cast<unsigned short>(
            config().getInt("server.port", 9980));

            std::cout << "🚀 Starting Advanced Calculator Server on port " << port << std::endl;
            std::cout << "📱 Open http://localhost:" << port << " in your browser" << std::endl;

            ServerSocket svs(port);
            HTTPServer srv(new CalculatorRequestHandlerFactory, svs, new HTTPServerParams);
            srv.start();

            std::cout << "✅ Server is running! Press Ctrl+C to stop." << std::endl;
            waitForTerminationRequest();

            std::cout << "🛑 Shutting down server..." << std::endl;
            srv.stop();
        }
        return Application::EXIT_OK;
    }

private:
    bool _helpRequested = false;
};

int main(int argc, char** argv)
{
    HTTPTimeServer app;
    return app.run(argc, argv);
}