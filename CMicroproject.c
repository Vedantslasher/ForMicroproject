#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>

#define CATEGORIES 5
#define MAX_MONTHS 60
#define MAX_NAME 80
#define SAVE_FILE "expense_tracker.txt"
#define RECOMMENDATIONS_FILE "recommendations.txt"
#define MAX_MONEY 1000000000.0

static const char *CATEGORY_NAMES[CATEGORIES] = {
    "Food", "Transport", "Shopping", "Education", "Entertainment"
};

static const char *BADGE_NAMES[3] = {
    "First Expense",
    "Budget Ninja",
    "Financial Legend"
};

typedef struct {
    char label[MAX_NAME];
    double income;
    double budget;
    double total;
    double savingsPercent;
    int withinBudget;
} CompletedMonth;

typedef struct {
    double income;
    double budget;
    double expenses[CATEGORIES];
    double savingsGoalPercent;
    int firstExpense;
    int earnedBadges[3];
    CompletedMonth completed[MAX_MONTHS];
    int completedCount;
} Tracker;

/* ===== Basic input helpers ===== */

static void trim(char *text)
{
    char *start = text;

    while (*start != '\0' && isspace((unsigned char)*start)) {
        start++;
    }

    if (start != text) {
        memmove(text, start, strlen(start) + 1);
    }

    size_t length = strlen(text);
    while (length > 0 && isspace((unsigned char)text[length - 1])) {
        text[--length] = '\0';
    }
}

static int readLine(const char *prompt, char *text, size_t size)
{
    printf("%s", prompt);

    if (fgets(text, (int)size, stdin) == NULL) {
        text[0] = '\0';
        clearerr(stdin);
        return 0;
    }

    text[strcspn(text, "\n\r")] = '\0';
    trim(text);

    if (text[0] == '\0') {
        printf("Input cannot be empty. Please try again.\n");
        return 0;
    }

    return 1;
}

static int readIntRange(const char *prompt, int minimum, int maximum,
                        int allowCancel, int *value)
{
    char text[100];

    for (;;) {
        if (!readLine(prompt, text, sizeof(text))) {
            continue;
        }

        char *end;
        errno = 0;
        long number = strtol(text, &end, 10);

        if (errno != 0 || end == text || *end != '\0') {
            printf("Please enter a whole number only.\n");
            continue;
        }

        if (allowCancel && number == 0) {
            *value = 0;
            printf("Cancelled.\n");
            return 0;
        }

        if (number < minimum || number > maximum) {
            printf("Please enter a value from %d to %d.\n", minimum, maximum);
            continue;
        }

        *value = (int)number;
        return 1;
    }
}

static int readDoubleRange(const char *prompt, double minimum, double maximum,
                           int allowCancel, double *value)
{
    char text[100];

    for (;;) {
        if (!readLine(prompt, text, sizeof(text))) {
            continue;
        }

        char *end;
        errno = 0;
        double number = strtod(text, &end);

        if (errno != 0 || end == text || *end != '\0') {
            printf("Please enter a valid number, for example 250.50.\n");
            continue;
        }

        if (allowCancel && number == 0.0) {
            *value = 0.0;
            printf("Cancelled.\n");
            return 0;
        }

        if (number < minimum || number > maximum) {
            printf("Please enter a value from %.2f to %.2f.\n", minimum, maximum);
            continue;
        }

        *value = number;
        return 1;
    }
}

/* ===== File handling ===== */

static int loadTracker(Tracker *tracker)
{
    memset(tracker, 0, sizeof(*tracker));
    tracker->savingsGoalPercent = 20.0;

    FILE *file = fopen(SAVE_FILE, "r");
    if (file == NULL) {
        if (errno == ENOENT) {
            printf("No save file found. Starting with sensible defaults.\n");
        } else {
            printf("Could not open '%s' for reading: %s\n", SAVE_FILE, strerror(errno));
        }
        return 0;
    }

    char line[300];
    int dataLines = 0;

    while (fgets(line, sizeof(line), file) != NULL) {
        line[strcspn(line, "\n\r")] = '\0';

        if (strncmp(line, "VERSION=", 8) == 0) {
            dataLines++;
        } else if (strncmp(line, "INCOME=", 7) == 0) {
            sscanf(line + 7, "%lf", &tracker->income);
        } else if (strncmp(line, "BUDGET=", 7) == 0) {
            sscanf(line + 7, "%lf", &tracker->budget);
        } else if (strncmp(line, "GOAL_PERCENT=", 13) == 0) {
            sscanf(line + 13, "%lf", &tracker->savingsGoalPercent);
        } else if (strncmp(line, "FIRST_EXPENSE=", 14) == 0) {
            sscanf(line + 14, "%d", &tracker->firstExpense);
        } else if (strncmp(line, "EXPENSE=", 8) == 0) {
            int category;
            double amount;
            if (sscanf(line + 8, "%d,%lf", &category, &amount) == 2 &&
                category >= 0 && category < CATEGORIES) {
                tracker->expenses[category] = amount;
            }
        } else if (strncmp(line, "BADGE=", 6) == 0) {
            int badge;
            if (sscanf(line + 6, "%d", &badge) == 1 &&
                badge >= 0 && badge < 3) {
                tracker->earnedBadges[badge] = 1;
            }
        } else if (strncmp(line, "MONTH=", 6) == 0) {
            if (tracker->completedCount < MAX_MONTHS) {
                CompletedMonth *month = &tracker->completed[tracker->completedCount];
                char label[MAX_NAME];
                if (sscanf(line + 6, "%79[^,],%lf,%lf,%lf,%lf,%d",
                           label, &month->income, &month->budget,
                           &month->total, &month->savingsPercent,
                           &month->withinBudget) == 6) {
                    strncpy(month->label, label, sizeof(month->label) - 1);
                    month->label[sizeof(month->label) - 1] = '\0';
                    tracker->completedCount++;
                }
            }
        }
    }

    if (ferror(file)) {
        printf("An error occurred while reading '%s'. Some data may be missing.\n", SAVE_FILE);
    }

    if (fclose(file) != 0) {
        printf("Could not close '%s' after reading.\n", SAVE_FILE);
    } else if (dataLines > 0) {
        printf("Saved tracker data loaded successfully.\n");
    }

    return 1;
}

static int saveTracker(const Tracker *tracker)
{
    FILE *file = fopen(SAVE_FILE, "w");
    if (file == NULL) {
        printf("ERROR: Could not open '%s' for writing: %s\n", SAVE_FILE, strerror(errno));
        return 0;
    }

    fprintf(file, "VERSION=1\n");
    fprintf(file, "INCOME=%.2f\n", tracker->income);
    fprintf(file, "BUDGET=%.2f\n", tracker->budget);
    fprintf(file, "GOAL_PERCENT=%.2f\n", tracker->savingsGoalPercent);
    fprintf(file, "FIRST_EXPENSE=%d\n", tracker->firstExpense);

    for (int i = 0; i < CATEGORIES; i++) {
        fprintf(file, "EXPENSE=%d,%.2f\n", i, tracker->expenses[i]);
    }

    for (int i = 0; i < 3; i++) {
        if (tracker->earnedBadges[i]) {
            fprintf(file, "BADGE=%d\n", i);
        }
    }

    for (int i = 0; i < tracker->completedCount; i++) {
        const CompletedMonth *month = &tracker->completed[i];
        fprintf(file, "MONTH=%s,%.2f,%.2f,%.2f,%.2f,%d\n",
                month->label, month->income, month->budget,
                month->total, month->savingsPercent, month->withinBudget);
    }

    if (ferror(file)) {
        printf("ERROR: An error occurred while writing '%s'.\n", SAVE_FILE);
        fclose(file);
        return 0;
    }

    if (fclose(file) != 0) {
        printf("ERROR: Could not close '%s' after saving.\n", SAVE_FILE);
        return 0;
    }

    printf("Saved successfully to '%s'.\n", SAVE_FILE);
    return 1;
}

/* ===== Arithmetic and display ===== */

static double totalExpenses(const Tracker *tracker)
{
    double total = 0.0;
    for (int i = 0; i < CATEGORIES; i++) {
        total += tracker->expenses[i];
    }
    return total;
}

static double savingsPercent(const Tracker *tracker)
{
    if (tracker->income <= 0.0) {
        return 0.0;
    }
    return ((tracker->income - totalExpenses(tracker)) / tracker->income) * 100.0;
}

static int highestCategory(const Tracker *tracker)
{
    int highest = 0;
    for (int i = 1; i < CATEGORIES; i++) {
        if (tracker->expenses[i] > tracker->expenses[highest]) {
            highest = i;
        }
    }
    return highest;
}

static void showBudgetProgress(const Tracker *tracker)
{
    double total = totalExpenses(tracker);

    printf("\nBudget progress: ");
    if (tracker->budget <= 0.0) {
        printf("No monthly budget set.\n");
        return;
    }

    double percent = (total / tracker->budget) * 100.0;
    if (percent < 80.0) {
        printf("%.1f%% used (%.2f remaining). On track.\n",
               percent, tracker->budget - total);
    } else if (percent <= 100.0) {
        printf("%.1f%% used (%.2f remaining). Approaching the budget limit.\n",
               percent, tracker->budget - total);
    } else {
        printf("%.1f%% used (%.2f over budget). Warning: budget exceeded!\n",
               percent, total - tracker->budget);
    }
}

static void setupTracker(Tracker *tracker)
{
    double income, budget, goal;

    printf("\n========== TRACKER SETUP =========\n");
    if (!readDoubleRange("Enter monthly income (Rs): ",
                         0.0, MAX_MONEY, 0, &income)) {
        return;
    }

    if (!readDoubleRange("Enter monthly budget (Rs): ",
                         0.0, MAX_MONEY, 0, &budget)) {
        return;
    }

    if (!readDoubleRange("Choose a savings goal percentage (0-100): ",
                         0.0, 100.0, 0, &goal)) {
        return;
    }

    tracker->income = income;
    tracker->budget = budget;
    tracker->savingsGoalPercent = goal;

    if (budget > income) {
        printf("Warning: The budget is higher than the entered income. Please review it.\n");
    }

    printf("\nSetup complete. Income, budget, and savings goal saved.\n");
    saveTracker(tracker);
}

static void addExpense(Tracker *tracker)
{
    printf("\n========== ADD EXPENSE =========\n");
    for (int i = 0; i < CATEGORIES; i++) {
        printf("%d. %s\n", i + 1, CATEGORY_NAMES[i]);
    }

    int category;
    if (!readIntRange("Select category (0 cancels): ", 1, CATEGORIES, 1, &category)) {
        return;
    }

    double amount;
    if (!readDoubleRange("Enter expense amount (Rs; 0 cancels): ",
                         0.0, MAX_MONEY, 1, &amount)) {
        return;
    }

    if (amount == 0.0) {
        printf("Expense not added.\n");
        return;
    }

    tracker->expenses[category - 1] += amount;
    if (tracker->expenses[category - 1] > MAX_MONEY) {
        tracker->expenses[category - 1] -= amount;
        printf("That entry would make a category total too large. Expense not added.\n");
        return;
    }

    if (!tracker->firstExpense) {
        tracker->firstExpense = 1;
        printf("First expense recorded!\n");
    }

    printf("Added Rs. %.2f to %s.\n", amount,
           CATEGORY_NAMES[category - 1]);

    saveTracker(tracker);
    showBudgetProgress(tracker);
}

static void viewSummary(const Tracker *tracker)
{
    double total = totalExpenses(tracker);
    double saved = tracker->income - total;

    printf("\n========== EXPENSE SUMMARY =========\n");
    for (int i = 0; i < CATEGORIES; i++) {
        printf("%-15s Rs. %10.2f\n", CATEGORY_NAMES[i], tracker->expenses[i]);
    }

    printf("------------------------------------------\n");
    printf("Monthly Income       Rs. %.2f\n", tracker->income);
    printf("Monthly Budget       Rs. %.2f\n", tracker->budget);
    printf("Total Expenses       Rs. %.2f\n", total);
    printf("Remaining Budget     Rs. %.2f\n", tracker->budget - total);
    printf("Amount Saved         Rs. %.2f\n", saved);
    printf("Savings Percentage   %.2f%%\n", savingsPercent(tracker));
    printf("Savings Goal         %.2f%%\n", tracker->savingsGoalPercent);

    if (total > 0.0) {
        int highest = highestCategory(tracker);
        printf("Highest category     %s (Rs. %.2f)\n",
               CATEGORY_NAMES[highest], tracker->expenses[highest]);
        for (int i = 0; i < CATEGORIES; i++) {
            printf("%s share            %.1f%%\n",
                   CATEGORY_NAMES[i], (tracker->expenses[i] / total) * 100.0);
        }
        if (tracker->income > 0.0) {
            printf("Income spent         %.2f%%\n", (total / tracker->income) * 100.0);
        }
    }

    printf("Estimated totals only; this summary is based on entered data.\n");

    showBudgetProgress(tracker);
}

static int writeRecommendations(const char *lines[], int count);

static void showAnalysisAndRecommendations(Tracker *tracker)
{
    const char *lines[10];
    char savingsText[160];
    char goalText[160];
    int count = 0;

    double total = totalExpenses(tracker);

    printf("\n========== SPENDING ANALYSIS AND RECOMMENDATIONS =========\n");
    viewSummary(tracker);

    if (total == 0.0) {
        lines[count++] = "No expenses are recorded yet. Add expenses to receive useful observations.";
    } else {
        if (tracker->expenses[0] > total * 0.35) {
            lines[count++] = "Food spending is your largest pattern (over 35% of spending); you may be a Foodie.";
        }

        if (tracker->expenses[2] > total * 0.30) {
            lines[count++] = "Shopping is a large share of expenses (over 30%); you may enjoy shopping.";
        }

        if (tracker->budget > 0.0 && total > tracker->budget) {
            lines[count++] = "Spending is over budget. Review optional planned purchases and avoid new non-essential expenses.";
        } else if (tracker->budget > 0.0 && total >= tracker->budget * 0.80) {
            lines[count++] = "Spending is close to the budget. Plan remaining needs before optional purchases.";
        } else {
            lines[count++] = "Spending is within the budget limit. Keep records current for accurate estimates.";
        }

        if (tracker->income > 0.0) {
            double savedPercent = savingsPercent(tracker);
            snprintf(savingsText, sizeof(savingsText),
                     "Estimated savings are Rs. %.2f (%.2f%% of income).",
                     tracker->income - total, savedPercent);
            lines[count++] = savingsText;

            if (savedPercent < tracker->savingsGoalPercent) {
                snprintf(goalText, sizeof(goalText),
                         "Your chosen savings goal is %.2f%%. Review optional spending while protecting essential needs.",
                         tracker->savingsGoalPercent);
                lines[count++] = goalText;
            } else {
                lines[count++] = "You are meeting your chosen savings goal. Keep progress realistic and sustainable.";
            }
        } else {
            lines[count++] = "Income is zero, so savings percentage is unavailable. Set income before comparing savings.";
        }

        lines[count++] = "A short purchase waiting period can help before optional spending decisions.";
    }

    lines[count++] = "Recommendations are general educational guidance, not financial-product advice.";
    writeRecommendations(lines, count);
}

static int writeRecommendations(const char *lines[], int count)
{
    FILE *file = fopen(RECOMMENDATIONS_FILE, "w");
    if (file == NULL) {
        printf("ERROR: Could not open '%s' for writing: %s\n",
               RECOMMENDATIONS_FILE, strerror(errno));
        return 0;
    }

    printf("\n========== RECOMMENDATIONS =========\n");
    for (int i = 0; i < count; i++) {
        fprintf(file, "%s\n", lines[i]);
        printf("- %s\n", lines[i]);
    }

    if (ferror(file)) {
        printf("ERROR: Writing '%s' failed.\n", RECOMMENDATIONS_FILE);
        fclose(file);
        return 0;
    }

    if (fclose(file) != 0) {
        printf("ERROR: Could not close '%s' after saving.\n",
               RECOMMENDATIONS_FILE);
        return 0;
    }

    printf("Latest recommendations saved in '%s'.\n", RECOMMENDATIONS_FILE);
    return 1;
}

/* ===== Completed months and achievements ===== */

static int validMonthLabel(const char *label)
{
    if (strlen(label) != 7 || label[4] != '-' ||
        !isdigit((unsigned char)label[0]) || !isdigit((unsigned char)label[1]) ||
        !isdigit((unsigned char)label[2]) || !isdigit((unsigned char)label[3]) ||
        !isdigit((unsigned char)label[5]) || !isdigit((unsigned char)label[6])) {
        return 0;
    }

    int month = (label[5] - '0') * 10 + (label[6] - '0');
    return month >= 1 && month <= 12;
}

static int monthAlreadyExists(const Tracker *tracker, const char *label)
{
    for (int i = 0; i < tracker->completedCount; i++) {
        if (strcmp(tracker->completed[i].label, label) == 0) {
            return 1;
        }
    }
    return 0;
}

static int consecutiveWithinBudget(const Tracker *tracker)
{
    int streak = 0;
    for (int i = tracker->completedCount - 1; i >= 0; i--) {
        if (!tracker->completed[i].withinBudget) {
            break;
        }
        streak++;
    }
    return streak;
}

static void earnBadge(Tracker *tracker, int badge)
{
    if (badge < 0 || badge >= 3 || tracker->earnedBadges[badge]) {
        return;
    }

    tracker->earnedBadges[badge] = 1;
    printf("BADGE EARNED: %s\n", BADGE_NAMES[badge]);
}

static void updateAchievements(Tracker *tracker)
{
    if (tracker->firstExpense) {
        earnBadge(tracker, 0);
    }

    int budgetStreak = consecutiveWithinBudget(tracker);
    if (budgetStreak >= 6) {
        earnBadge(tracker, 1);
    }

    int legendStreak = 0;
    for (int i = tracker->completedCount - 1;
         i >= 0 && legendStreak < 6; i--) {
        if (!tracker->completed[i].withinBudget ||
            tracker->completed[i].savingsPercent < tracker->savingsGoalPercent) {
            break;
        }
        legendStreak++;
    }
    if (legendStreak >= 6) {
        earnBadge(tracker, 2);
    }
}

static void completeMonth(Tracker *tracker)
{
    char label[MAX_NAME];

    printf("\n========== COMPLETE MONTH =========\n");
    if (!readLine("Enter month label (YYYY-MM, for example 2026-12; 0 cancels): ",
                  label, sizeof(label))) {
        return;
    }

    if (strcmp(label, "0") == 0) {
        printf("Cancelled.\n");
        return;
    }

    if (!validMonthLabel(label)) {
        printf("Invalid month label. Use YYYY-MM with a month from 01 to 12.\n");
        return;
    }

    if (monthAlreadyExists(tracker, label)) {
        printf("That month is already marked complete.\n");
        return;
    }

    double total = totalExpenses(tracker);
    viewSummary(tracker);

    char answer[20];
    if (!readLine("Confirm this month is complete and record its totals? (y/n): ",
                  answer, sizeof(answer))) {
        return;
    }

    if (tolower((unsigned char)answer[0]) != 'y' || strlen(answer) != 1) {
        printf("Month completion cancelled. Totals were not changed.\n");
        return;
    }

    if (tracker->completedCount >= MAX_MONTHS) {
        memmove(&tracker->completed[0], &tracker->completed[1],
                (MAX_MONTHS - 1) * sizeof(CompletedMonth));
        tracker->completedCount = MAX_MONTHS - 1;
    }

    CompletedMonth *month = &tracker->completed[tracker->completedCount++];
    strncpy(month->label, label, sizeof(month->label) - 1);
    month->label[sizeof(month->label) - 1] = '\0';
    month->income = tracker->income;
    month->budget = tracker->budget;
    month->total = total;
    month->savingsPercent = savingsPercent(tracker);
    month->withinBudget = (tracker->budget >= 0.0 && total <= tracker->budget);

    printf("Month %s confirmed complete. Totals stored.\n", label);
    updateAchievements(tracker);

    for (int i = 0; i < CATEGORIES; i++) {
        tracker->expenses[i] = 0.0;
    }

    printf("Current category totals reset for the next month.\n");
    saveTracker(tracker);
}

static void showBadges(const Tracker *tracker)
{
    printf("\n========== ACHIEVEMENTS =========\n");

    for (int i = 0; i < 3; i++) {
        printf("%s: %s\n", BADGE_NAMES[i],
               tracker->earnedBadges[i] ? "EARNED" : "Not earned");
    }

    int budgetStreak = consecutiveWithinBudget(tracker);

    printf("\nAchievement rules and progress:\n");
    printf("- First Expense: earned after your first expense is recorded.\n");
    printf("- Budget Ninja: %d / 6 consecutive within-budget completed months.\n",
           budgetStreak > 6 ? 6 : budgetStreak);
    printf("- Financial Legend: 6 consecutive completed months must be within budget\n");
    printf("  and meet the chosen savings goal of %.2f%%.\n",
           tracker->savingsGoalPercent);
    printf("- No achievement is awarded repeatedly.\n");

    printf("\nCompleted months recorded: %d\n", tracker->completedCount);
    for (int i = 0; i < tracker->completedCount; i++) {
        const CompletedMonth *month = &tracker->completed[i];
        printf("%s: spent Rs. %.2f, saved %.2f%%, %s budget\n",
               month->label, month->total, month->savingsPercent,
               month->withinBudget ? "within" : "over");
    }
}
static void showMenu(void)
{
    printf("\n=====================================\n");
    printf("      MONTHLY EXPENSE TRACKER\n");
    printf("=====================================\n");
    printf("1. Set up or edit income and budget\n");
    printf("2. Add expense\n");
    printf("3. View summary, analysis, and recommendations\n");
    printf("4. Review and complete this month\n");
    printf("5. View achievements and progress\n");
    printf("6. Exit\n");
}

int main(void)
{
    Tracker tracker;
    loadTracker(&tracker);

    int choice;
    do {
        showMenu();
        readIntRange("Enter your choice (1-6): ", 1, 6, 0, &choice);

        switch (choice) {
        case 1:
            setupTracker(&tracker);
            break;
        case 2:
            addExpense(&tracker);
            break;
        case 3:
            showAnalysisAndRecommendations(&tracker);
            break;
        case 4:
            completeMonth(&tracker);
            break;
        case 5:
            showBadges(&tracker);
            break;
        case 6:
            printf("\nThank you for using the Expense Tracker!\n");
            break;
        }

        updateAchievements(&tracker);
    } while (choice != 6);

    return 0;
}