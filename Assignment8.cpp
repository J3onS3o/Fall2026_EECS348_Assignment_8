/*
Program Name: EECS 348 Assignment 8
Description: Modifies Gemini's version of Assignment 7 to use a one-method MySQL Facade, load five tables from CSV files, and run twelve queries.
Inputs: MySQL username and password; course.csv, enrollment.csv, faculty.csv, offering.csv, student.csv.
Outputs: Numbered query descriptions and formatted result tables, or error messages.
Collaborators: Madelyn Armitage (author of the Assignment 7 base code)
Other Sources: ChatGPT (Madelyn's base code and revisions), Gemini (selected base for Assignment 8), Claude (improvements to Gemini's version).
Author: Josselyn
Creation Date: 12/10/2026
*/
#include <iostream> // Provides console input and output.
#include <iomanip> // Provides column alignment and padding.
#include <string> // Stores credentials, SQL and result values.
#include <vector> // Stores headers, widths and one result row.
#include <memory> // Manages database resources automatically.
#include <algorithm> // Provides max for determining column widths.
#include <stdexcept> // Provides runtime_error for failed validation.
#include <fstream> // Reads the CSV files (added for Assignment 8).
#include <sstream> // Splits CSV lines and parses dates (added for Assignment 8).
#include <mysql_driver.h> // Provides the MySQL driver instance.
#include <mysql_connection.h> // Provides the connection interface.
#include <cppconn/statement.h> // Provides SQL statement execution.
#include <cppconn/resultset.h> // Provides access to returned rows.
#include <cppconn/resultset_metadata.h> // Provides column labels and display widths.
#include <cppconn/exception.h> // Provides MySQL exception details.
using namespace std; // Allows standard library names without a prefix.

// Source: Madelyn Armitage (ChatGPT); unchanged for Assignment 8; separate formatting class inspired by Claude.
class ResultPrinter { // Formats results without storing all rows in an application vector.
private: // Keeps formatting helpers internal.
    void printBorder(const vector<size_t>& widths) const { // Draws a horizontal table boundary.
        cout << '+'; // Starts the boundary.
        for (size_t width : widths) { // Visits every column width.
            cout << string(width + 2, '-') << '+'; // Adds dashes and a column separator.
        } // Ends the column loop.
        cout << '\n'; // Moves to the next output line.
    } // Ends border printing.
    void printRow(const vector<string>& row, const vector<size_t>& widths) const { // Prints a single aligned row.
        cout << '|'; // Starts the row boundary.
        for (size_t i = 0; i < row.size(); ++i) { // Visits each cell.
            cout << ' ' << left << setw(static_cast<int>(widths[i])) << row[i] << " |"; // Pads the cell and closes its column.
        } // Ends the cell loop.
        cout << '\n'; // Finishes the row.
    } // Ends row printing.
public: // Exposes the result display method.
    void print(sql::ResultSet& results) const { // Reads and prints one row at a time.
        sql::ResultSetMetaData* metadata = results.getMetaData(); // Obtains result column information.
        size_t columnCount = metadata->getColumnCount(); // Determines the number of columns.
        vector<string> headers; // Holds the column labels.
        vector<size_t> widths; // Holds the corresponding display widths.
        vector<string> row; // Reuses storage for one row only.
        headers.reserve(columnCount); // Allocates space for all labels in advance.
        widths.reserve(columnCount); // Allocates space for all widths in advance.
        row.reserve(columnCount); // Allocates space for one complete row in advance.
        for (size_t i = 1; i <= columnCount; ++i) { // Connector column indexes begin at one.
            string label = metadata->getColumnLabel(i).asStdString(); // Reads the column label.
            headers.push_back(label); // Adds the label to the header vector.
            widths.push_back(max(max(label.size(), size_t(4)), size_t(metadata->getColumnDisplaySize(i)))); // Fits the label, NULL and declared display size.
        } // Ends header preparation.
        printBorder(widths); // Prints the top boundary.
        printRow(headers, widths); // Prints the column labels.
        printBorder(widths); // Separates labels from data.
        size_t count = 0; // Tracks the number of displayed rows.
        while (results.next()) { // Advances through the returned records.
            row.clear(); // Removes previous values while retaining vector capacity.
            for (size_t i = 1; i <= columnCount; ++i) { // Reads every column in the current record.
                row.push_back(results.isNull(i) ? "NULL" : results.getString(i).asStdString()); // Converts SQL NULL or the actual value to text.
            } // Ends value retrieval.
            printRow(row, widths); // Displays the record immediately.
            ++count; // Counts the displayed record.
        } // Ends result iteration.
        printBorder(widths); // Closes the table.
        cout << count << " row(s)\n\n"; // Reports how many records were displayed.
    } // Ends result printing.
}; // Ends ResultPrinter.

// Source: Gemini's MySQLFacade (from Madelyn's DatabaseConnection); reduced to one method by Claude.
class MySQLFacade { // Hides connecting, executing and printing behind one method.
private: // Keeps every MySQL detail internal.
    unique_ptr<sql::Connection> connection; // Releases the connection automatically.
    unique_ptr<sql::Statement> statement; // Releases the statement before the connection.
    ResultPrinter printer; // Formats any rows a command returns.
public: // Exposes the constructor and the single method.
    MySQLFacade(const string& username, const string& password) { // Opens the assigned database.
        sql::mysql::MySQL_Driver* driver = sql::mysql::get_mysql_driver_instance(); // Obtains the shared driver.
        connection.reset(driver->connect("mysql.eecs.ku.edu", username, password)); // Connects using the original hostname.
        connection->setSchema(username); // Selects the database matching the username.
        statement.reset(connection->createStatement()); // Creates a reusable SQL statement.
    } // Ends connection setup.
    int sqlCommand(std::string command) { // Runs any SQL command and returns the changed-row count.
        if (statement->execute(command)) { // True means the command produced a result set.
            unique_ptr<sql::ResultSet> results(statement->getResultSet()); // Takes ownership of the rows.
            printer.print(*results); // Displays the rows as a table.
            return 0; // A SELECT changes no rows.
        } // Ends result handling.
        return static_cast<int>(statement->getUpdateCount()); // Reports how many rows changed.
    } // Ends the single Facade method.
}; // Ends MySQLFacade.

// Source: Madelyn Armitage (ChatGPT; schemas from instructor ZIP); CSV helpers by Gemini; single loader by Claude.
class TableManager { // Creates and populates the five assignment tables.
private: // Keeps individual table setup methods internal.
    MySQLFacade& db; // Uses the existing Facade without copying it.
    // CSV helpers below: from Gemini's version, kept by Claude with the number formatter removed.
    static string stripUtf8Bom(const string& text) { // Removes a leading UTF-8 byte order mark.
        if (text.rfind("\xEF\xBB\xBF", 0) == 0) return text.substr(3); // Drops the three marker bytes.
        return text; // Leaves other text unchanged.
    } // Ends stripUtf8Bom.
    static string stripCarriageReturn(string line) { // Handles Windows line endings.
        if (!line.empty() && line.back() == '\r') line.pop_back(); // Removes a trailing carriage return.
        return line; // Returns the cleaned line.
    } // Ends stripCarriageReturn.
    static string trimSpaces(const string& text) { // Trims spaces and tabs from both ends.
        size_t start = 0; // Marks the first kept character.
        while (start < text.size() && (text[start] == ' ' || text[start] == '\t')) ++start; // Skips leading blanks.
        size_t end = text.size(); // Marks one past the last kept character.
        while (end > start && (text[end - 1] == ' ' || text[end - 1] == '\t')) --end; // Skips trailing blanks.
        return text.substr(start, end - start); // Returns the trimmed value.
    } // Ends trimSpaces.
    static vector<string> parseCsvLine(const string& line) { // Splits a line into fields, allowing quotes.
        vector<string> fields; // Holds the finished fields.
        string current; // Builds the field being read.
        bool inQuotes = false; // Tracks whether we are inside double quotes.
        for (size_t i = 0; i < line.size(); ++i) { // Visits each character.
            char ch = line[i]; // Reads the character.
            if (ch == '"') { // A double quote needs special handling.
                if (inQuotes && i + 1 < line.size() && line[i + 1] == '"') { // Two quotes mean one literal quote.
                    current.push_back('"'); // Keeps one quote.
                    ++i; // Skips its partner.
                } else { // A single quote mark opens or closes a field.
                    inQuotes = !inQuotes; // Flips the quoted state.
                } // Ends quote handling.
            } else if (ch == ',' && !inQuotes) { // An unquoted comma ends the field.
                fields.push_back(trimSpaces(current)); // Saves the field.
                current.clear(); // Starts the next one.
            } else { // Any other character belongs to the field.
                current.push_back(ch); // Appends it.
            } // Ends character handling.
        } // Ends the character loop.
        fields.push_back(trimSpaces(current)); // Saves the last field.
        return fields; // Returns the whole record.
    } // Ends parseCsvLine.
    static string formatSqlString(const string& value) { // Turns a field into a SQL value.
        if (value.empty()) return "NULL"; // Empty fields become NULL.
        string quoted = "'"; // Opens the literal.
        for (char ch : value) { // Visits each character.
            if (ch == '\'' || ch == '\\') quoted.push_back('\\'); // Escapes quotes and backslashes.
            quoted.push_back(ch); // Copies the character.
        } // Ends escaping.
        return quoted + "'"; // Closes the literal.
    } // Ends formatSqlString.
    static string formatSqlDate(const string& value) { // Converts M/D/YYYY to a SQL date.
        if (value.empty()) return "NULL"; // Empty dates become NULL.
        int month = 0, day = 0, year = 0; // Holds the date parts.
        char slash1 = '\0', slash2 = '\0'; // Holds the separators.
        istringstream parser(value); // Prepares to read the parts.
        if (!(parser >> month >> slash1 >> day >> slash2 >> year) || slash1 != '/' || slash2 != '/') { // Validates the format.
            throw runtime_error("Invalid date format in CSV: " + value); // Rejects a bad date.
        } // Ends validation.
        return "'" + to_string(year) + "-" + to_string(month) + "-" + to_string(day) + "'"; // Writes year-month-day.
    } // Ends formatSqlDate.
    // Single loader below: written by Claude to replace Gemini's five repeated loading blocks.
    void loadCsv(const string& table, const string& filename) { // Loads one CSV file into one table.
        ifstream file(filename); // Opens the file once.
        if (!file.is_open()) throw runtime_error("Failed to open CSV file: " + filename); // Reports a missing file.
        string line, columns, rows; // Holds the input line and SQL pieces.
        if (!getline(file, line)) throw runtime_error("CSV file is empty: " + filename); // Requires a header.
        vector<string> headers = parseCsvLine(stripUtf8Bom(stripCarriageReturn(line))); // Reads column names.
        for (const string& name : headers) columns += (columns.empty() ? "" : ",") + name; // Builds the column list.
        while (getline(file, line)) { // Reads one record at a time.
            line = stripCarriageReturn(line); // Removes the carriage return.
            if (trimSpaces(line).empty()) continue; // Skips blank lines.
            vector<string> fields = parseCsvLine(line); // Splits the record.
            if (fields.size() != headers.size()) throw runtime_error("Column count mismatch in " + filename); // Checks shape.
            string values; // Holds this record's SQL values.
            for (size_t i = 0; i < fields.size(); ++i) { // Converts each field.
                values += (i == 0 ? "" : ",") + // Separates values with commas.
                    (headers[i] == "FacHireDate" ? formatSqlDate(fields[i]) : formatSqlString(fields[i])); // Picks the format.
            } // Ends field conversion.
            rows += (rows.empty() ? "(" : ",(") + values + ")"; // Adds the record to the batch.
        } // Ends the record loop.
        if (!rows.empty()) db.sqlCommand("INSERT INTO " + table + " (" + columns + ") VALUES " + rows); // Inserts the batch.
    } // Ends loadCsv.
    void createStudentTable() { // Defines and loads Student.
        db.sqlCommand(R"SQL(CREATE TABLE Student (StdNo CHAR(11), StdFirstName VARCHAR(50), StdLastName VARCHAR(50), StdCity VARCHAR(50), StdState CHAR(2), StdZip CHAR(10), StdMajor CHAR(6), StdClass	CHAR(6), StdGPA	DECIMAL(3,2) DEFAULT 0,	PRIMARY KEY (StdNo)))SQL"); // Creates the original schema and primary key.
        loadCsv("Student", "student.csv"); // Populates Student from its CSV file (changed for Assignment 8).
    } // Ends table initialization.

    void createFacultyTable() { // Defines and loads Faculty.
        db.sqlCommand(R"SQL(CREATE TABLE Faculty (FacNo	CHAR(11), FacFirstName VARCHAR(30), FacLastName	VARCHAR(30), FacCity VARCHAR(30),FacState CHAR(2), FacDept CHAR(10), FacRank CHAR(4), FacSalary	DECIMAL(10,2), FacSupervisor CHAR(11), FacHireDate	DATE, FacZipCode CHAR(10), PRIMARY KEY (FacNo)))SQL"); // Creates the original schema and primary key.
        loadCsv("Faculty", "faculty.csv"); // Populates Faculty from its CSV file (changed for Assignment 8).
    } // Ends table initialization.

    void createCourseTable() { // Defines and loads Course.
        db.sqlCommand(R"SQL(CREATE TABLE Course (CourseNo CHAR(6), CrsDesc VARCHAR(50), CrsUnits INTEGER, PRIMARY KEY (CourseNo)))SQL"); // Creates the original schema and primary key.
        loadCsv("Course", "course.csv"); // Populates Course from its CSV file (changed for Assignment 8).
    } // Ends table initialization.

    void createOfferingTable() { // Defines and loads Offering.
        db.sqlCommand(R"SQL(CREATE TABLE Offering (OfferNo INTEGER, CourseNo CHAR(6), OffTerm CHAR(6), OffYear INTEGER, OffLocation VARCHAR(30), OffTime VARCHAR(10), FacNo CHAR(11), OffDays CHAR(6) DEFAULT 'MW', PRIMARY KEY (OfferNo)))SQL"); // Creates the original schema and primary key.
        loadCsv("Offering", "offering.csv"); // Populates Offering from its CSV file (changed for Assignment 8).
    } // Ends table initialization.

    void createEnrollmentTable() { // Defines and loads Enrollment.
        db.sqlCommand(R"SQL(CREATE TABLE Enrollment (OfferNo INTEGER, StdNo CHAR(11), EnrGrade DECIMAL(3,2), PRIMARY KEY (OfferNo, StdNo)))SQL"); // Creates the original schema and primary key.
        loadCsv("Enrollment", "enrollment.csv"); // Populates Enrollment from its CSV file (changed for Assignment 8).
    } // Ends table initialization.

public: // Exposes table setup to the application.
    explicit TableManager(MySQLFacade& connection) : db(connection) {} // Shares the active connection.
    void createTables() { // Resets the five tables and loads the CSV records.
        db.sqlCommand("DROP TABLE IF EXISTS Enrollment, Offering, Course, Faculty, Student"); // Removes all five assignment tables in one call.
        createStudentTable(); // Creates and loads student records.
        createFacultyTable(); // Creates and loads faculty records.
        createCourseTable(); // Creates and loads course definitions.
        createOfferingTable(); // Creates and loads course offerings.
        createEnrollmentTable(); // Creates and loads enrollment records.
    } // Ends complete table setup.
}; // Ends TableManager.

// Source: Madelyn Armitage (ChatGPT query logic); Facade calls by Gemini; affected-row check moved here by Claude.
class Assignment8 { // Coordinates database setup and query execution.
private: // Keeps application components internal.
    MySQLFacade db; // Owns the active database session.
    TableManager tables; // Manages schema and initial data using that session.
    void query(int number, const string& description, const string& selectSQL, // Accepts the query label and selection.
               const string& changeSQL = "") { // Optionally accepts a single-record modification.
        cout << number << ". " << description << "\n"; // Displays the numbered assignment requirement.
        if (!changeSQL.empty() && db.sqlCommand(changeSQL) != 1) { // Performs any change and checks one row changed.
            throw runtime_error("Expected one affected row."); // Stops on a missing or broad change.
        } // Ends change validation.
        db.sqlCommand(selectSQL); // Retrieves and prints the query results.
    } // Ends the query helper.
public: // Exposes application setup and execution.
    Assignment8(const string& username, const string& password) : db(username, password), tables(db) {} // Initializes components in dependency order.
    void createTables() { tables.createTables(); } // Delegates setup to the table manager.
    void runQueries() { // Runs the twelve original queries in the required order.
        query(1, // Filters student records by major.
            "Retrieve all student information for those whose major is 'IS' from the Student table.", // Supplies the required query description.
            "SELECT * FROM Student WHERE StdMajor = 'IS'"); // Supplies SQL text for this operation.
        query(2, // Groups enrollment records by student and keeps counts above two.
            "Retrieve the student numbers (StdNo) of students who have enrolled in more than two courses from the Enrollment table.", // Supplies the required query description.
            "SELECT StdNo FROM Enrollment GROUP BY StdNo HAVING COUNT(*) > 2"); // Supplies SQL text for this operation.
        query(3, // Includes hire dates through the end of 2010.
            "List the first and last names of all professors from the Faculty table who have been employed for more than 15 years as of 2025, including those hired in 2010 or earlier.", // Supplies the required query description.
            "SELECT FacFirstName, FacLastName FROM Faculty WHERE FacHireDate < '2011-01-01'"); // Supplies SQL text for this operation.
        query(4, // Filters summer 2020 and removes duplicate course numbers.
            "Retrieve all course numbers from the Offering table that were offered in Summer 2020.", // Supplies the required query description.
            "SELECT DISTINCT CourseNo FROM Offering WHERE OffTerm = 'SUMMER' AND OffYear = 2020"); // Supplies SQL text for this operation.
        query(5, // Matches five-digit and extended ZIP codes.
            "List the first and last names of all professors from the Faculty table who live in Zip code 98114.", // Supplies the required query description.
            "SELECT FacFirstName, FacLastName FROM Faculty WHERE FacZipCode LIKE '98114%'"); // Supplies SQL text for this operation.
        query(6, // Finds the largest GPA below the maximum GPA.
            "Retrieve the second-highest GPA from the Student table.", // Supplies the required query description.
            "SELECT MAX(StdGPA) AS SecondHighestGPA FROM Student " // Supplies SQL text for this operation.
            "WHERE StdGPA < (SELECT MAX(StdGPA) FROM Student)"); // Supplies SQL text for this operation.
        query(7, // Matches student and faculty identification numbers.
            "Retrieve the first and last names of individuals who appear in both the Student and Faculty tables.", // Supplies the required query description.
            "SELECT s.StdFirstName, s.StdLastName FROM Student s " // Supplies SQL text for this operation.
            "INNER JOIN Faculty f ON s.StdNo = f.FacNo"); // Supplies SQL text for this operation.
        query(8, // Counts enrollment records for each student, including zero.
            "Retrieve the student number (StdNo), first and last names, and the number of selected courses from the Student and Enrollment tables.", // Supplies the required query description.
            "SELECT s.StdNo, s.StdFirstName, s.StdLastName, COUNT(e.StdNo) AS NumberOfCourses " // Supplies SQL text for this operation.
            "FROM Student s LEFT JOIN Enrollment e ON s.StdNo = e.StdNo " // Supplies SQL text for this operation.
            "GROUP BY s.StdNo, s.StdFirstName, s.StdLastName"); // Supplies SQL text for this operation.
        query(9, // Sorts salaries descending and breaks ties by faculty number.
            "Retrieve the first and last names of professors, along with their salaries, for the top three highest-paid professors from the Faculty table.", // Supplies the required query description.
            "SELECT FacFirstName, FacLastName, FacSalary FROM Faculty " // Supplies SQL text for this operation.
            "ORDER BY FacSalary DESC, FacNo ASC LIMIT 3"); // Supplies SQL text for this operation.
        query(10, // Inserts Alice before displaying the full student table.
            "Insert a junior CS student named ALICE SMITH from TOPEKA, KS, Zip 66610-1234, with student number 888-88-8888 and a GPA of 3.85 into the Student table. Then display the updated table using SELECT * FROM Student.", // Supplies the required query description.
            "SELECT * FROM Student", // Supplies SQL text for this operation.
            "INSERT INTO Student (StdNo, StdFirstName, StdLastName, StdCity, StdState, StdZip, StdMajor, StdClass, StdGPA) " // Supplies SQL text for this operation.
            "VALUES ('888-88-8888', 'ALICE', 'SMITH', 'TOPEKA', 'KS', '66610-1234', 'CS', 'JR', 3.85)"); // Supplies SQL text for this operation.
        query(11, // Finds students without matching enrollment records.
            "Retrieve all student information from the Student table for students who do not have any enrollment records in the Enrollment table.", // Supplies the required query description.
            "SELECT s.* FROM Student s WHERE NOT EXISTS " // Supplies SQL text for this operation.
            "(SELECT 1 FROM Enrollment e WHERE e.StdNo = s.StdNo)"); // Supplies SQL text for this operation.
        query(12, // Updates Bob by unique ID and displays the resulting table.
            "Student BOB NORBERT has moved to Overland Park, Kansas (KS). Update the StdCity and StdZip fields in the Student table to reflect this change, and then display the updated table using SELECT * FROM Student.", // Supplies the required query description.
            "SELECT * FROM Student", // Supplies SQL text for this operation.
            // No exact ZIP was specified; 66212 is assumed. Update state as well to keep the address consistent.
            "UPDATE Student SET StdCity = 'OVERLAND PARK', StdState = 'KS', StdZip = '66212' " // Supplies SQL text for this operation.
            "WHERE StdNo = '124-56-7890' AND StdFirstName = 'BOB' AND StdLastName = 'NORBERT'"); // Supplies SQL text for this operation.
    } // Ends the twelve-query sequence.
}; // Ends Assignment8.

// Source: Madelyn Armitage (ChatGPT); class name changed by Gemini.
int main() { // Starts the application.
    try { // Handles validation, connection and execution errors.
        string username, password; // Holds credentials entered at runtime.
        cout << "MySQL username: "; // Requests the assigned username.
        getline(cin, username); // Reads the username.
        cout << "MySQL password (input visible): "; // Requests the password without storing it in source.
        getline(cin, password); // Reads the password.
        if (username.empty() || password.empty()) { // Rejects missing credentials.
            throw runtime_error("Username and password must not be empty."); // Reports invalid input.
        } // Ends empty-input validation.
        Assignment8 assignment(username, password); // Connects and initializes the application object.
        assignment.createTables(); // Resets and populates the assignment tables.
        assignment.runQueries(); // Executes and displays all twelve queries.
        return 0; // Indicates successful completion.
    } catch (const sql::SQLException& error) { // Handles MySQL-specific exceptions.
        cerr << "MySQL error: " << error.what() // Reports the database error message.
             << "\nError code: " << error.getErrorCode() // Reports the numeric MySQL error code.
             << "\nSQLState: " << error.getSQLState() << '\n'; // Reports the standardized SQL error state.
    } catch (const exception& error) { // Handles other errors, including input validation.
        cerr << "Error: " << error.what() << '\n'; // Prints the diagnostic message.
    } // Ends error handling.
    return 1; // Indicates unsuccessful completion.
} // Ends main.