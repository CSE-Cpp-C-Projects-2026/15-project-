#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <list>
#include <set>
#include <map>
#include <queue>
#include <stack>
#include <algorithm>
#include <stdexcept>
#include <cctype>
#include <limits>
using namespace std;

const int MAX_QTY = 10000;   // [NEW] maximum quantity allowed per batch (TC22)

bool hasLetter(const string& text) {
    for (unsigned char ch : text)
        if (isalpha(ch)) return true;
    return false;
}

bool isNegativeNumber(const string& text) {
    try {
        size_t used = 0;
        double value = stod(text, &used);
        return used == text.size() && value < 0;
    } catch (...) {
        return false;
    }
}

// [NEW] safe numeric input: non-numeric input no longer breaks cin (TC10, TC28)
bool readInt(int &x) {
    if (cin >> x) return true;
    if (cin.eof()) return false;
    cin.clear();
    cin.ignore(numeric_limits<streamsize>::max(), '\n');
    return false;
}
bool readDouble(double &x) {
    if (cin >> x) return true;
    if (cin.eof()) return false;
    cin.clear();
    cin.ignore(numeric_limits<streamsize>::max(), '\n');
    return false;
}
string lower(string s) {
    for (char &c : s) c = tolower((unsigned char)c);
    return s;
}
vector<string> split(const string& line) {
    vector<string> parts;
    string part;
    stringstream ss(line);
    while (getline(ss, part, '|')) parts.push_back(part);
    return parts;
}

struct Medicine { string id, name, category, unit; double price; int reorderLevel; };
struct Supplier { string id, name, contact; };
struct Batch { string id, medicineID, supplierID, receivedDate, expiryDate; int quantity; };
// [CHANGED] Purchase and Sale now keep batch, date, status (and payment for Sale)
struct Purchase { string id, batchID, date, status; int quantity = 0; double total = 0; };
struct Sale { string id, batchID, date, status; int quantity = 0; double total = 0; double paid = 0; };

class Quantity {
public:
    int value;
    Quantity(int v = 0) { value = v; }
    bool operator<(Quantity q) { return value < q.value; }
};

template <class T>
T findLarger(T a, T b) { return a > b ? a : b; }

template <class T>
class Counter {
public:
    int count(vector<T> items) { return items.size(); }
};

template <class T>
int findPos(vector<T> &v, string id) {
    for (int i = 0; i < v.size(); i++)
        if (v[i].id == id) return i;
    return -1;
}

class Report {
public:
    virtual void display() { cout << "General report\n"; }
    virtual ~Report() {}
};

class StockReport : public Report {
public:
    void display() override { cout << "Stock report is selected.\n"; }
};

class Pharmacy {
    vector<Medicine> medicines;
    vector<Supplier> suppliers;
    vector<Batch> batches;
    vector<Purchase> purchases;
    vector<Sale> sales;

    list<string> activityList;
    set<string> medicineIDs;
    map<string, int> stockMap;
    queue<string> pendingTasks;
    queue<string> requestQueue;   // [NEW] FIFO queue of pending sale/purchase requests (TC15)
    stack<string> recentActions;

    friend void showSummary(Pharmacy p);

    // [CHANGED] now saves suppliers, purchases and sales also (TC24)
    void save() {
        ofstream f1("medicines.txt"), f2("batches.txt"), f3("suppliers.txt"),
                 f4("purchases.txt"), f5("sales.txt");
        f1.precision(10); f4.precision(10); f5.precision(10);
        for (Medicine m : medicines)
            f1 << m.id << "|" << m.name << "|" << m.category << "|" << m.unit << "|" << m.price << "|" << m.reorderLevel << "\n";
        for (Batch b : batches)
            f2 << b.id << "|" << b.medicineID << "|" << b.supplierID << "|" << b.quantity << "|" << b.receivedDate << "|" << b.expiryDate << "\n";
        for (Supplier s : suppliers)
            f3 << s.id << "|" << s.name << "|" << s.contact << "\n";
        for (Purchase p : purchases)
            f4 << p.id << "|" << p.batchID << "|" << p.quantity << "|" << p.total << "|" << p.date << "|" << p.status << "\n";
        for (Sale s : sales)
            f5 << s.id << "|" << s.batchID << "|" << s.quantity << "|" << s.total << "|" << s.paid << "|" << s.date << "|" << s.status << "\n";
    }

    // [NEW] reload text files when the program starts (TC25, TC26)
    void load() {
        try {
            string line;
            ifstream f1("medicines.txt");
            while (getline(f1, line)) {
                vector<string> p = split(line);
                if (p.size() < 6) continue;
                Medicine m;
                m.id = p[0]; m.name = p[1]; m.category = p[2]; m.unit = p[3];
                m.price = stod(p[4]); m.reorderLevel = stoi(p[5]);
                medicines.push_back(m);
                medicineIDs.insert(m.id);
            }
            ifstream f3("suppliers.txt");
            while (getline(f3, line)) {
                vector<string> p = split(line);
                if (p.size() < 3) continue;
                Supplier s;
                s.id = p[0]; s.name = p[1]; s.contact = p[2];
                suppliers.push_back(s);
            }
            ifstream f2("batches.txt");
            while (getline(f2, line)) {
                vector<string> p = split(line);
                if (p.size() < 6) continue;
                Batch b;
                b.id = p[0]; b.medicineID = p[1]; b.supplierID = p[2];
                b.quantity = stoi(p[3]); b.receivedDate = p[4]; b.expiryDate = p[5];
                batches.push_back(b);
                stockMap[b.medicineID] += b.quantity;
            }
            ifstream f4("purchases.txt");
            while (getline(f4, line)) {
                vector<string> p = split(line);
                if (p.size() < 6) continue;
                Purchase pu;
                pu.id = p[0]; pu.batchID = p[1]; pu.quantity = stoi(p[2]);
                pu.total = stod(p[3]); pu.date = p[4]; pu.status = p[5];
                purchases.push_back(pu);
                if (pu.status == "Pending") requestQueue.push("P|" + pu.id);
            }
            ifstream f5("sales.txt");
            while (getline(f5, line)) {
                vector<string> p = split(line);
                if (p.size() < 7) continue;
                Sale s;
                s.id = p[0]; s.batchID = p[1]; s.quantity = stoi(p[2]);
                s.total = stod(p[3]); s.paid = stod(p[4]); s.date = p[5]; s.status = p[6];
                sales.push_back(s);
                if (s.status == "Pending") requestQueue.push("S|" + s.id);
            }
            if (!medicines.empty() || !suppliers.empty() || !batches.empty())
                cout << "Saved records loaded.\n";
        } catch (...) {
            cout << "Some saved records could not be read.\n";
        }
    }

public:
    Pharmacy() { cout << "Pharmacy system started.\n"; load(); }
    ~Pharmacy() { cout << "Pharmacy system closed.\n"; }

    void addMedicine() {
        Medicine m;
        cout << "Enter medicine ID: ";
        getline(cin, m.id);
        if (m.id.empty()) { cout << "Invalid ID. Medicine ID cannot be blank.\n"; return; }
        if (findPos(medicines, m.id) != -1) { cout << "Medicine ID already exists.\n"; return; }
        cout << "Enter medicine name: ";
        getline(cin, m.name);
        if (!hasLetter(m.name)) { cout << "Invalid medicine name. Enter a name containing letters.\n"; return; }
        cout << "Enter category: ";
        getline(cin, m.category);
        if (!hasLetter(m.category)) { cout << "Invalid category. Enter a category containing letters.\n"; return; }
        cout << "Enter unit: ";
        getline(cin, m.unit);
        if (m.unit.empty() || isNegativeNumber(m.unit)) { cout << "Invalid unit. Unit cannot be empty or negative.\n"; return; }
        cout << "Enter price: ";
        if (!readDouble(m.price) || m.price <= 0) { cout << "Invalid price. Enter a number greater than zero.\n"; return; }
        cout << "Enter reorder level: ";
        if (!readInt(m.reorderLevel) || m.reorderLevel < 0) { cout << "Invalid reorder level. Enter zero or a positive whole number.\n"; return; }
        medicines.push_back(m);
        medicineIDs.insert(m.id);
        activityList.push_back("Medicine added");
        recentActions.push("Medicine added");
        save();
        cout << "Medicine added successfully.\n";
    }

    void displayMedicines() {
        if (medicines.empty()) { cout << "No medicine records.\n"; return; }
        for (Medicine m : medicines)
            cout << "\nID: " << m.id << "\nName: " << m.name << "\nCategory: " << m.category
                 << "\nUnit: " << m.unit << "\nPrice: " << m.price << "\nReorder level: " << m.reorderLevel << "\n";
    }

    void searchMedicine() {
        string id;
        cout << "Enter medicine ID: ";
        cin >> id;
        int pos = findPos(medicines, id);
        if (pos == -1) cout << "Medicine not found.\n";
        else cout << "Medicine name: " << medicines[pos].name << "\nPrice: " << medicines[pos].price << "\n";
    }

    // [CHANGED] price is validated before it is stored
    void updateMedicine() {
        string id;
        cout << "Enter medicine ID to update: ";
        cin >> id;
        int pos = findPos(medicines, id);
        if (pos == -1) { cout << "Medicine not found.\n"; return; }
        double price;
        cout << "Enter new price: ";
        if (!readDouble(price) || price <= 0) { cout << "Invalid price.\n"; return; }
        medicines[pos].price = price;
        cout << "Medicine updated.\n";
        save();
    }

    // [CHANGED] blank name/contact rejected, data saved (TC06, TC24)
    void addSupplier() {
        Supplier s;
        cout << "Enter supplier ID: ";
        getline(cin, s.id);
        if (s.id.empty()) { cout << "Invalid ID. Supplier ID cannot be blank.\n"; return; }
        if (findPos(suppliers, s.id) != -1) { cout << "Supplier ID already exists.\n"; return; }
        cout << "Enter supplier name: ";
        getline(cin, s.name);
        if (!hasLetter(s.name)) { cout << "Invalid supplier name. Name cannot be blank.\n"; return; }
        cout << "Enter contact: ";
        getline(cin, s.contact);
        if (s.contact.empty()) { cout << "Invalid contact. Contact cannot be blank.\n"; return; }
        suppliers.push_back(s);
        save();
        cout << "Supplier added.\n";
    }

    void displaySuppliers() {
        if (suppliers.empty()) { cout << "No supplier records.\n"; return; }
        for (Supplier s : suppliers)
            cout << s.id << "  " << s.name << "  " << s.contact << "\n";
    }

    void addBatch() {
        Batch b;
        cout << "Enter batch ID: ";
        cin >> b.id;
        if (findPos(batches, b.id) != -1) { cout << "Batch already exists.\n"; return; }
        cout << "Enter medicine ID: ";
        cin >> b.medicineID;
        if (findPos(medicines, b.medicineID) == -1) { cout << "Medicine does not exist.\n"; return; }
        cout << "Enter supplier ID: ";
        cin >> b.supplierID;
        if (findPos(suppliers, b.supplierID) == -1) { cout << "Supplier does not exist.\n"; return; }
        cout << "Enter quantity: ";
        if (!readInt(b.quantity) || b.quantity <= 0) { cout << "Quantity must be positive.\n"; return; }
        if (b.quantity > MAX_QTY) { cout << "Quantity exceeds maximum allowed (" << MAX_QTY << ").\n"; return; }
        cout << "Enter received date (YYYY-MM-DD): ";
        cin >> b.receivedDate;
        cout << "Enter expiry date (YYYY-MM-DD): ";
        cin >> b.expiryDate;
        batches.push_back(b);
        stockMap[b.medicineID] += b.quantity;
        cout << "Batch added successfully.\n";
        save();
    }

    void displayStock() {
        if (batches.empty()) { cout << "No stock records.\n"; return; }
        for (Batch b : batches)
            cout << "Batch: " << b.id << " Medicine: " << b.medicineID
                 << " Quantity: " << b.quantity << " Expiry: " << b.expiryDate << "\n";
    }

    void checkExpiry() {
        if (batches.empty()) { cout << "No stock records.\n"; return; }
        string today;
        cout << "Enter today's date (YYYY-MM-DD): ";
        cin >> today;
        for (Batch b : batches) {
            if (b.expiryDate <= today) cout << "Expired batch: " << b.id << "\n";
            else cout << "Batch " << b.id << " expiry date: " << b.expiryDate << "\n";
        }
    }

    // [CHANGED] stores batch/date/status, checks capacity, queues the request
    void recordPurchase() {
        Purchase p;
        string supplierID, batchID;
        cout << "Enter purchase ID: ";
        cin >> p.id;
        if (findPos(purchases, p.id) != -1) { cout << "Purchase ID already exists.\n"; return; }
        cout << "Enter supplier ID: ";
        cin >> supplierID;
        if (findPos(suppliers, supplierID) == -1) { cout << "Supplier not found.\n"; return; }
        cout << "Enter batch ID: ";
        cin >> batchID;
        int pos = findPos(batches, batchID);
        if (pos == -1) { cout << "Batch not found. Add the batch first.\n"; return; }
        cout << "Enter purchase quantity: ";
        if (!readInt(p.quantity) || p.quantity <= 0) { cout << "Invalid quantity.\n"; return; }
        if (batches[pos].quantity + p.quantity > MAX_QTY) {
            cout << "Quantity exceeds maximum capacity (" << MAX_QTY << ") for a batch.\n"; return;
        }
        cout << "Enter purchase date: ";
        cin >> p.date;
        int mpos = findPos(medicines, batches[pos].medicineID);
        p.batchID = batchID;
        p.status = "Pending";
        p.total = p.quantity * medicines[mpos].price;
        batches[pos].quantity += p.quantity;
        stockMap[batches[pos].medicineID] += p.quantity;
        purchases.push_back(p);
        requestQueue.push("P|" + p.id);
        cout << "Purchase recorded (Pending). Total amount: " << p.total << "\n";
        save();
    }

    // [CHANGED] stores batch/date/status, queues the request
    void recordSale() {
        Sale s;
        string batchID;
        cout << "Enter sales ID: ";
        cin >> s.id;
        if (findPos(sales, s.id) != -1) { cout << "Sales ID already exists.\n"; return; }
        cout << "Enter batch ID: ";
        cin >> batchID;
        int pos = findPos(batches, batchID);
        if (pos == -1) { cout << "Batch not found.\n"; return; }
        cout << "Enter sales quantity: ";
        if (!readInt(s.quantity) || s.quantity <= 0 || s.quantity > batches[pos].quantity) {
            cout << "Invalid quantity or insufficient stock.\n";
            return;
        }
        cout << "Enter sales date: ";
        cin >> s.date;
        int mpos = findPos(medicines, batches[pos].medicineID);
        s.batchID = batchID;
        s.status = "Pending";
        s.total = s.quantity * medicines[mpos].price;
        batches[pos].quantity -= s.quantity;
        stockMap[batches[pos].medicineID] -= s.quantity;
        sales.push_back(s);
        requestQueue.push("S|" + s.id);
        cout << "Sale recorded (Pending). Bill amount: " << s.total << "\n";
        save();
    }

    // [NEW] status update / cancel (TC12, TC13, TC14)
    void updateStatus() {
        int type;
        string id, status;
        cout << "1. Sale\n2. Purchase\nEnter type: ";
        if (!readInt(type) || (type != 1 && type != 2)) { cout << "Invalid choice.\n"; return; }
        cout << "Enter transaction ID: ";
        cin >> id;
        cout << "Enter new status (Completed / Cancelled): ";
        cin >> status;
        if (status != "Completed" && status != "Cancelled") { cout << "Invalid status.\n"; return; }
        if (type == 1) {
            int pos = findPos(sales, id);
            if (pos == -1) { cout << "Sale not found.\n"; return; }
            if (sales[pos].status != "Pending") { cout << "Invalid status transition. Only Pending can be changed.\n"; return; }
            if (status == "Cancelled") {
                if (sales[pos].paid > 0) { cout << "Sale has payments and cannot be cancelled.\n"; return; }
                int bpos = findPos(batches, sales[pos].batchID);
                batches[bpos].quantity += sales[pos].quantity;
                stockMap[batches[bpos].medicineID] += sales[pos].quantity;
            }
            sales[pos].status = status;
        } else {
            int pos = findPos(purchases, id);
            if (pos == -1) { cout << "Purchase not found.\n"; return; }
            if (purchases[pos].status != "Pending") { cout << "Invalid status transition. Only Pending can be changed.\n"; return; }
            if (status == "Cancelled") {
                int bpos = findPos(batches, purchases[pos].batchID);
                if (batches[bpos].quantity < purchases[pos].quantity) { cout << "Cannot cancel. Stock already used.\n"; return; }
                batches[bpos].quantity -= purchases[pos].quantity;
                stockMap[batches[bpos].medicineID] -= purchases[pos].quantity;
            }
            purchases[pos].status = status;
        }
        cout << "Status updated to " << status << ".\n";
        save();
    }

    // [NEW] process queued requests in the order they were submitted (TC15)
    void processRequests() {
        if (requestQueue.empty()) { cout << "No pending requests.\n"; return; }
        while (!requestQueue.empty()) {
            string r = requestQueue.front();
            requestQueue.pop();
            string id = r.substr(2);
            if (r[0] == 'S') {
                int pos = findPos(sales, id);
                if (pos != -1 && sales[pos].status == "Pending") {
                    sales[pos].status = "Completed";
                    cout << "Processed sale " << id << "\n";
                }
            } else {
                int pos = findPos(purchases, id);
                if (pos != -1 && purchases[pos].status == "Pending") {
                    purchases[pos].status = "Completed";
                    cout << "Processed purchase " << id << "\n";
                }
            }
        }
        save();
    }

    // [NEW] partial payment, outstanding recalculated (TC17)
    void recordPayment() {
        string id;
        double amount;
        cout << "Enter sales ID: ";
        cin >> id;
        int pos = findPos(sales, id);
        if (pos == -1) { cout << "Sale not found.\n"; return; }
        if (sales[pos].status == "Cancelled") { cout << "Cancelled sale cannot accept payment.\n"; return; }
        double due = sales[pos].total - sales[pos].paid;
        cout << "Outstanding amount: " << due << "\nEnter payment amount: ";
        if (!readDouble(amount) || amount <= 0 || amount > due) { cout << "Invalid payment amount.\n"; return; }
        sales[pos].paid += amount;
        cout << "Payment recorded. Outstanding amount: " << sales[pos].total - sales[pos].paid << "\n";
        save();
    }

    void lowStockReport() {
        bool found = false;
        for (Medicine m : medicines) {
            int total = 0;
            for (Batch b : batches)
                if (b.medicineID == m.id) total += b.quantity;
            if (total <= m.reorderLevel) {
                cout << m.name << " has low stock. Quantity: " << total << "\n";
                found = true;
            }
        }
        if (!found) cout << "No low stock medicines.\n";
    }

    void salesReport() {
        if (sales.empty()) { cout << "No sales records available.\n"; return; }
        for (Sale s : sales)
            cout << "Sale ID: " << s.id << " Quantity: " << s.quantity << " Total: " << s.total
                 << " Paid: " << s.paid << " Outstanding: " << s.total - s.paid
                 << " Date: " << s.date << " Status: " << s.status << "\n";
    }

    void purchaseReport() {
        if (purchases.empty()) { cout << "No purchase records available.\n"; return; }
        for (Purchase p : purchases)
            cout << "Purchase ID: " << p.id << " Quantity: " << p.quantity << " Total: " << p.total
                 << " Date: " << p.date << " Status: " << p.status << "\n";
    }

    // [NEW] exception report for pending transactions (TC19)
    void pendingReport() {
        bool found = false;
        for (Sale s : sales)
            if (s.status == "Pending") { cout << "Pending sale: " << s.id << " Total: " << s.total << "\n"; found = true; }
        for (Purchase p : purchases)
            if (p.status == "Pending") { cout << "Pending purchase: " << p.id << " Total: " << p.total << "\n"; found = true; }
        if (!found) cout << "No pending transactions.\n";
    }

    // [NEW] date-wise / category-wise sales summary (TC18)
    void summaryReport() {
        int type;
        string key;
        double sum = 0;
        bool found = false;
        cout << "1. By date\n2. By category\nEnter choice: ";
        if (!readInt(type) || (type != 1 && type != 2)) { cout << "Invalid choice.\n"; return; }
        cout << (type == 1 ? "Enter date: " : "Enter category: ");
        cin >> ws; getline(cin, key);
        for (Sale s : sales) {
            string cat = "";
            int bpos = findPos(batches, s.batchID);
            if (bpos != -1) {
                int mpos = findPos(medicines, batches[bpos].medicineID);
                if (mpos != -1) cat = medicines[mpos].category;
            }
            if ((type == 1 && s.date == key) || (type == 2 && lower(cat) == lower(key))) {
                cout << "Sale ID: " << s.id << " Quantity: " << s.quantity << " Total: " << s.total
                     << " Status: " << s.status << "\n";
                if (s.status != "Cancelled") sum += s.total;
                found = true;
            }
        }
        if (!found) cout << "No matching records found.\n";
        else cout << "Total sales amount: " << sum << "\n";
    }

    // [CHANGED] sort by name / price / ID (TC20)
    void sortMedicines() {
        if (medicines.empty()) { cout << "No medicine records.\n"; return; }
        int field;
        cout << "Sort by: 1. Name  2. Price  3. ID\nEnter choice: ";
        if (!readInt(field) || field < 1 || field > 3) { cout << "Invalid sort choice.\n"; return; }
        sort(medicines.begin(), medicines.end(), [field](Medicine a, Medicine b) {
            if (field == 1) return a.name < b.name;
            if (field == 2) return a.price < b.price;
            return a.id < b.id;
        });
        cout << "Medicines sorted.\n";
        displayMedicines();
    }

    // [NEW] filter medicines by category (TC21)
    void filterMedicines() {
        string cat;
        bool found = false;
        cout << "Enter category to filter: ";
        cin >> ws; getline(cin, cat);
        for (Medicine m : medicines)
            if (lower(m.category) == lower(cat)) {
                cout << "ID: " << m.id << " Name: " << m.name << " Category: " << m.category
                     << " Price: " << m.price << "\n";
                found = true;
            }
        if (!found) cout << "No matching medicines found.\n";
    }

    int totalQuantity(int i) {
        if (i == batches.size()) return 0;
        return batches[i].quantity + totalQuantity(i + 1);
    }

    // [CHANGED] two more report options
    void selectReport() {
        void (Pharmacy::*report)();
        int choice;
        cout << "1. Sales report\n2. Purchase report\n3. Pending transactions\n4. Summary (date / category)\nEnter choice: ";
        if (!readInt(choice)) { cout << "Invalid choice.\n"; return; }
        if (choice == 1) report = &Pharmacy::salesReport;
        else if (choice == 2) report = &Pharmacy::purchaseReport;
        else if (choice == 3) report = &Pharmacy::pendingReport;
        else if (choice == 4) report = &Pharmacy::summaryReport;
        else { cout << "Invalid choice.\n"; return; }
        (this->*report)();
    }

    // [CHANGED] all medicine fields are written (TC27)
    void saveBinary() {
        ofstream f("medicine_backup.dat", ios::binary);
        if (!f) throw runtime_error("Unable to open binary file.");
        auto writeStr = [&](const string& s) {
            int n = s.size();
            f.write((char*)&n, sizeof(n));
            f.write(s.c_str(), n);
        };
        int n = medicines.size();
        f.write((char*)&n, sizeof(n));
        for (Medicine m : medicines) {
            writeStr(m.id);
            writeStr(m.name);
            writeStr(m.category);
            writeStr(m.unit);
            f.write((char*)&m.price, sizeof(m.price));
            f.write((char*)&m.reorderLevel, sizeof(m.reorderLevel));
        }
        cout << "Binary backup saved.\n";
    }

    // [CHANGED] all fields restored, corrupted file handled safely (TC26, TC27)
    void loadBinary() {
        ifstream f("medicine_backup.dat", ios::binary);
        if (!f) { cout << "Backup file not found.\n"; return; }
        auto readStr = [&](string& s) {
            int n = 0;
            f.read((char*)&n, sizeof(n));
            if (!f || n < 0 || n > 1000) throw runtime_error("Backup file is corrupted.");
            s.resize(n);
            f.read(&s[0], n);
        };
        int n = 0;
        f.read((char*)&n, sizeof(n));
        if (!f || n < 0) throw runtime_error("Backup file is corrupted.");
        for (int i = 0; i < n; i++) {
            Medicine m;
            readStr(m.id);
            readStr(m.name);
            readStr(m.category);
            readStr(m.unit);
            f.read((char*)&m.price, sizeof(m.price));
            f.read((char*)&m.reorderLevel, sizeof(m.reorderLevel));
            if (!f) throw runtime_error("Backup file is corrupted.");
            int pos = findPos(medicines, m.id);
            if (pos == -1) medicines.push_back(m);
            else medicines[pos] = m;
            medicineIDs.insert(m.id);
        }
        cout << "Binary records loaded.\n";
        save();
    }


    void showDynamicReport() {
        Report *r = new StockReport();
        r->display();
        delete r;
    }

    void showSTLExamples() {
        activityList.push_back("Checked reports");
        pendingTasks.push("Check expiry dates");
        recentActions.push("Opened STL examples");

        cout << "Activity count: " << activityList.size() << "\n";
        cout << "Unique medicine IDs: " << medicineIDs.size() << "\n";
        cout << "Pending task: " << pendingTasks.front() << "\n";
        cout << "Recent action: " << recentActions.top() << "\n";

        Counter<Medicine> c;
        cout << "Medicine record count: " << c.count(medicines) << "\n";

        Quantity q1(totalQuantity(0)), q2(100);
        cout << "Larger quantity: " << findLarger(q1.value, q2.value) << "\n";
    }

    // [CHANGED] options 1-19 same; 20-23 new; Exit moved to 24
    void menu() {
        const char *items[] = {"Add Medicine", "Display Medicines", "Search Medicine", "Update Medicine",
            "Add Supplier", "Display Suppliers", "Add Batch / Stock", "Display Stock", "Check Expiry",
            "Record Purchase", "Record Sale", "Low Stock Report", "Sales / Purchase Reports",
            "Sort Medicines", "Total Stock Quantity", "Save Binary Backup", "Load Binary Backup",
            "Dynamic Report", "STL Concept Examples", "Update Transaction Status",
            "Process Pending Requests", "Record Payment", "Filter Medicines", "Exit"};
        const int EXIT = 24;
        int choice;

        do {
            cout << "\n===== PHARMACY INVENTORY SYSTEM =====\n";
            for (int i = 0; i < EXIT; i++)
                cout << i + 1 << ". " << items[i] << "\n";
            cout << "Enter choice: ";
            if (!readInt(choice)) {
                if (cin.eof()) break;
                choice = 0;
            }
            else cin.ignore(numeric_limits<streamsize>::max(), '\n');   // discard rest of the menu line

            try {
                switch (choice) {
                    case 1: addMedicine(); break;
                    case 2: displayMedicines(); break;
                    case 3: searchMedicine(); break;
                    case 4: updateMedicine(); break;
                    case 5: addSupplier(); break;
                    case 6: displaySuppliers(); break;
                    case 7: addBatch(); break;
                    case 8: displayStock(); break;
                    case 9: checkExpiry(); break;
                    case 10: recordPurchase(); break;
                    case 11: recordSale(); break;
                    case 12: lowStockReport(); break;
                    case 13: selectReport(); break;
                    case 14: sortMedicines(); break;
                    case 15: cout << "Total quantity: " << totalQuantity(0) << "\n"; break;
                    case 16: saveBinary(); break;
                    case 17: loadBinary(); break;
                    case 18: showDynamicReport(); break;
                    case 19: showSTLExamples(); break;
                    case 20: updateStatus(); break;
                    case 21: processRequests(); break;
                    case 22: recordPayment(); break;
                    case 23: filterMedicines(); break;
                    case 24: save(); cout << "Thank you.\n"; break;
                    default: cout << "Invalid menu choice.\n";
                }
            }
            catch (exception &e) {
                cout << "Error: " << e.what() << "\n";
            }
        } while (choice != EXIT);
    }
};

void showSummary(Pharmacy p) {
    cout << "Pharmacy system summary displayed.\n";
}

int main() {
    Pharmacy p;
    p.menu();
    return 0;
}
